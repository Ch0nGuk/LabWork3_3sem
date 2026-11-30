#include "ChannelInspector.h"
#include "RoutePlanner.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDrag>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QFrame>
#include <QGestureEvent>
#include <QResizeEvent>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QPalette>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace
{
const QColor background("#1e1f20");
const QColor text("#f0e7dc");
const QColor accent("#ffd09a");
constexpr qreal nodeRadius = 27;
constexpr qreal hitWidth = 20;
constexpr auto nodeMime = "application/x-network-node";

QString number(double value)
{
    return QLocale().toString(value, 'g', 4);
}

class QuantityField final : public QDoubleSpinBox
{
protected:
    QString textFromValue(double value) const override
    {
        QLocale displayLocale = locale();
        displayLocale.setNumberOptions(displayLocale.numberOptions() | QLocale::OmitGroupSeparator);
        QString result = displayLocale.toString(value, 'f', decimals());
        const QString separator = displayLocale.decimalPoint();
        const QString zero = displayLocale.zeroDigit();
        if (result.contains(separator))
        {
            while (result.endsWith(zero))
            {
                result.chop(zero.size());
            }
            if (result.endsWith(separator))
            {
                result.chop(separator.size());
            }
        }
        return result;
    }
};

QString nodeName(std::size_t index)
{
    QString name(QChar(static_cast<char16_t>(u'A' + index % 26)));
    if (index >= 26)
    {
        name += QString::number(static_cast<qulonglong>(index / 26 + 1));
    }
    return name;
}

class NodeItem final : public QGraphicsItem
{
public:
    const std::size_t index;
    bool sender = false;
    bool receiver = false;
    bool connecting = false;
    std::function<void()> moved;
    std::function<void(QPoint)> clicked;

    explicit NodeItem(std::size_t id) : index(id)
    {
        setFlag(ItemSendsGeometryChanges);
        setAcceptedMouseButtons(Qt::LeftButton);
        setCursor(Qt::PointingHandCursor);
        setZValue(1);
    }

    QRectF boundingRect() const override { return {-62, -39, 124, 92}; }

    void setEditing(bool enabled)
    {
        setFlag(ItemIsMovable, enabled);
        setCursor(enabled ? Qt::OpenHandCursor : Qt::PointingHandCursor);
    }

    QPainterPath shape() const override
    {
        QPainterPath path;
        path.addRoundedRect(QRectF(-nodeRadius, -22, 2 * nodeRadius, 44), 8, 8);
        return path;
    }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override
    {
        const QRectF device(-nodeRadius, -22, 2 * nodeRadius, 44);
        const bool endpoint = sender || receiver;
        painter->setPen(QPen(endpoint || connecting ? QColor("#bc8a65") : QColor("#66574d"),
                            endpoint || connecting ? 1.8 : 1.1));
        painter->setBrush(endpoint ? QColor("#342a24") : QColor("#2b2928"));
        painter->drawRoundedRect(device, 8, 8);

        painter->setPen(text);
        QFont font = painter->font();
        font.setPixelSize(20);
        font.setBold(true);
        painter->setFont(font);
        const QString name = nodeName(index);
        const int nameWidth = painter->fontMetrics().horizontalAdvance(name);
        if (nameWidth > device.width() - 8)
        {
            font.setPixelSize(std::max(8, static_cast<int>(20 * (device.width() - 8) / nameWidth)));
            painter->setFont(font);
        }
        painter->drawText(device.translated(0, -4), Qt::AlignCenter, name);

        painter->setPen(Qt::NoPen);
        painter->setBrush(endpoint ? QColor("#d1996c") : QColor("#90755f"));
        for (const int x : {-8, 0, 8})
        {
            painter->drawRoundedRect(QRectF(x - 2, 10, 4, 3), 1.1, 1.1);
        }

        const QRectF caption(-62, nodeRadius + 8, 124, 16);
        if (endpoint)
        {
            font.setPixelSize(12);
            font.setBold(false);
            painter->setFont(font);
            painter->setPen(QColor("#b5a392"));
            painter->drawText(caption, Qt::AlignCenter, sender && receiver ? "Источник и цель"
                                  : sender ? "Отправитель" : "Получатель");
        }
    }

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override
    {
        if (change == ItemPositionHasChanged && moved)
        {
            moved();
        }
        return QGraphicsItem::itemChange(change, value);
    }

    void mousePressEvent(QGraphicsSceneMouseEvent* event) override
    {
        pressScreen = event->screenPos();
        pressPosition = pos();
        dragged = false;
        if (flags().testFlag(ItemIsMovable))
        {
            setCursor(Qt::ClosedHandCursor);
            QGraphicsItem::mousePressEvent(event);
        }
        else
        {
            event->accept();
        }
    }

    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override
    {
        dragged = dragged || (event->screenPos() - pressScreen).manhattanLength() >= QApplication::startDragDistance();
        if (dragged && flags().testFlag(ItemIsMovable))
        {
            QGraphicsItem::mouseMoveEvent(event);
        }
    }

    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override
    {
        QGraphicsItem::mouseReleaseEvent(event);
        setCursor(flags().testFlag(ItemIsMovable) ? Qt::OpenHandCursor : Qt::PointingHandCursor);
        if (!dragged)
        {
            setPos(pressPosition);
            const auto screenPosition = event->screenPos();
            clicked(screenPosition);
        }
    }

private:
    QPoint pressScreen;
    QPointF pressPosition;
    bool dragged = false;
};

struct WaterSpan
{
    bool forward;
    double tail;
    double front;
};

class ChannelItem final : public QGraphicsItem
{
public:
    NodeItem& first;
    NodeItem& second;
    ChannelData channel{1.0, 10.0};
    bool highlighted = false;
    std::function<void()> clicked;

    void setInspected(bool selected)
    {
        inspected = selected;
        if (!selected) usage.reset();
        update();
    }

    void setUsage(std::optional<int> percent)
    {
        if (percent != usage)
        {
            usage = percent;
            update();
        }
    }

    ChannelItem(NodeItem& from, NodeItem& to) : first(from), second(to)
    {
        setAcceptedMouseButtons(Qt::LeftButton);
        setCursor(Qt::PointingHandCursor);
        updatePosition();
        refreshLabel();
    }

    void setLabelScale(qreal scale)
    {
        if (scale == labelScale)
        {
            return;
        }
        prepareGeometryChange();
        labelScale = scale;
        updateHitShape();
        update();
    }

    void updatePosition()
    {
        prepareGeometryChange();
        setPos(first.pos());
        const QPointF end = second.pos() - first.pos();
        centerline = QPainterPath();
        trackHitShape = QPainterPath();
        hitShape = QPainterPath();
        samples.clear();
        labelRect = QRectF();
        length = 0;

        const qreal chord = std::hypot(end.x(), end.y());
        if (chord <= 2 * nodeRadius)
        {
            update();
            return;
        }

        centerline.moveTo(QPointF());
        samples.push_back({QPointF(), 0});
        const qreal elbow = std::min(std::abs(end.x()) * .38, std::abs(end.y()) / 2);
        if (elbow >= 4)
        {
            const qreal horizontal = std::copysign(elbow, end.x());
            const QPointF knee1(horizontal, end.y() / 2);
            const QPointF knee2(end.x() - horizontal, end.y() / 2);
            const qreal corner = std::min<qreal>(5, elbow / 2);
            const auto retreat = [corner](QPointF center, QPointF toward) {
                const QPointF delta = toward - center;
                return center + delta * (corner / std::hypot(delta.x(), delta.y()));
            };
            addStraight(retreat(knee1, QPointF()));
            addCorner(knee1, retreat(knee1, knee2));
            addStraight(retreat(knee2, knee1));
            addCorner(knee2, retreat(knee2, end));
        }
        addStraight(end);

        QPainterPathStroker stroker;
        stroker.setWidth(hitWidth);
        stroker.setCapStyle(Qt::FlatCap);
        trackHitShape = stroker.createStroke(centerline);

        const qreal labelWidth = std::min<qreal>(154, chord - 2 * nodeRadius - 5);
        if (labelWidth >= 40)
        {
            QPointF middle = pointAt(length / 2);
            if (std::abs(end.x()) < std::abs(end.y()) * .23)
            {
                // Keep the upright link visible, including its active segment.
                middle.rx() += labelWidth / 2 + 7;
            }
            else
            {
                middle.ry() -= 11;
            }
            labelRect = {middle.x() - labelWidth / 2, middle.y() - 10, labelWidth, 20};
        }
        updateHitShape();
        update();
    }

    void refreshLabel()
    {
        setToolTip(QString("%1 — %2\n%3 МБ/с · %4 с")
            .arg(nodeName(first.index), nodeName(second.index), number(channel.capacity), number(channel.delay)));
        update();
    }

    void setFlow(std::vector<WaterSpan> flow, double phase)
    {
        if (water.empty() && flow.empty())
        {
            return;
        }
        water = std::move(flow);
        flowPhase = phase;
        update();
    }

    QRectF boundingRect() const override
    {
        if (hitShape.isEmpty())
        {
            return {};
        }
        return hitShape.controlPointRect().adjusted(-12, -12, 12, 13);
    }

    QPainterPath shape() const override { return hitShape; }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override
    {
        if (centerline.isEmpty())
        {
            return;
        }

        drawTrack(*painter, centerline, 7.5, QColor("#282421"));
        drawTrack(*painter, centerline, inspected ? 4.3 : 3.4,
                  inspected || highlighted ? QColor("#a47250") : QColor("#594e44"));
        for (const auto& span : water)
        {
            paintFlow(*painter, span);
        }

        if (!labelRect.isEmpty())
        {
            paintLabel(*painter);
        }
    }

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override { event->accept(); }

    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override
    {
        if (shape().contains(event->pos()))
        {
            clicked();
        }
    }

private:
    struct TrackPoint
    {
        QPointF position;
        qreal distance;
    };

    QPainterPath centerline;
    QPainterPath trackHitShape;
    QPainterPath hitShape;
    QRectF labelRect;
    qreal labelScale = 1;
    std::vector<TrackPoint> samples;
    qreal length = 0;
    std::vector<WaterSpan> water;
    bool inspected = false;
    std::optional<int> usage;
    double flowPhase = 0;

    void addSample(QPointF position)
    {
        const QPointF delta = position - samples.back().position;
        length += std::hypot(delta.x(), delta.y());
        samples.push_back({position, length});
    }

    void addStraight(QPointF end)
    {
        centerline.lineTo(end);
        addSample(end);
    }

    void addCorner(QPointF knee, QPointF end)
    {
        const QPointF start = centerline.currentPosition();
        centerline.quadTo(knee, end);
        // Only the rounded corners need subdivision, regardless of the length of the link.
        for (int step = 1; step <= 4; ++step)
        {
            const qreal t = step / 4.0;
            const qreal u = 1 - t;
            addSample(start * (u * u) + knee * (2 * u * t) + end * (t * t));
        }
    }

    QPointF pointAt(qreal distance) const
    {
        const auto next = std::upper_bound(samples.begin(), samples.end(), distance,
            [](qreal value, const TrackPoint& point) { return value < point.distance; });
        if (next == samples.end())
        {
            return samples.back().position;
        }
        if (next == samples.begin())
        {
            return next->position;
        }
        const auto& previous = *(next - 1);
        const qreal fraction = (distance - previous.distance) / (next->distance - previous.distance);
        return previous.position + (next->position - previous.position) * fraction;
    }

    static void drawTrack(QPainter& painter, const QPainterPath& path, qreal width, const QColor& color)
    {
        painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);
    }

    QTransform labelTransform() const
    {
        const qreal x = labelRect.left() > pointAt(length / 2).x()
            ? labelRect.left() : labelRect.center().x();
        const qreal y = labelRect.center().y();
        QTransform transform;
        transform.translate(x, y);
        transform.scale(labelScale, labelScale);
        transform.translate(-x, -y);
        return transform;
    }

    void updateHitShape()
    {
        hitShape = trackHitShape;
        if (!labelRect.isEmpty())
        {
            QPainterPath labelShape;
            labelShape.addRoundedRect(labelRect, 6, 6);
            hitShape = hitShape.united(labelTransform().map(labelShape));
        }
    }

    void paintLabel(QPainter& painter) const
    {
        painter.save();
        painter.setWorldTransform(labelTransform(), true);
        QFont font = painter.font();
        font.setPixelSize(12);
        font.setBold(inspected);
        painter.setFont(font);
        const QString label = usage
            ? QString("%1–%2 · %3%").arg(nodeName(first.index), nodeName(second.index)).arg(*usage)
            : QString("%1 МБ/с · %2 с").arg(number(channel.capacity), number(channel.delay));
        const qreal width = std::min<qreal>(labelRect.width(), painter.fontMetrics().horizontalAdvance(label) + 14);
        const qreal x = labelRect.left() > pointAt(length / 2).x()
            ? labelRect.left() : labelRect.center().x() - width / 2;
        const QRectF rect(x, labelRect.y(), width, labelRect.height());
        painter.setBrush(inspected ? QColor("#453126") : QColor("#252322"));
        painter.setPen(inspected ? QPen(QColor("#a2704e"), 1) : QPen(Qt::NoPen));
        painter.drawRoundedRect(rect, 5, 5);
        painter.setPen(inspected ? accent : QColor("#cfc0b0"));
        painter.drawText(rect, Qt::AlignCenter, painter.fontMetrics().elidedText(label, Qt::ElideRight, width - 7));
        painter.restore();
    }

    void paintFlow(QPainter& painter, const WaterSpan& span) const
    {
        const qreal join = nodeRadius;
        const qreal travel = length - 2 * join;
        const qreal left = join + travel * (span.forward ? span.tail : 1 - span.front);
        const qreal right = join + travel * (span.forward ? span.front : 1 - span.tail);
        const qreal width = std::min<qreal>(3.4, right - left);
        if (width <= 0)
        {
            return;
        }

        QPainterPath active(pointAt(left));
        for (const auto& point : samples)
        {
            if (point.distance > left && point.distance < right)
            {
                active.lineTo(point.position);
            }
        }
        active.lineTo(pointAt(right));
        drawTrack(painter, active, width + 3, QColor("#845638"));
        drawTrack(painter, active, width, QColor("#e69d62"));

        const qreal spacing = std::max<qreal>(26, length / 300);
        const qreal phase = std::fmod(span.forward ? flowPhase : -flowPhase, spacing);
        const qreal first = std::ceil((left + 2 - phase) / spacing) * spacing + phase;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#ffddb2"));
        for (qreal distance = first; distance < right - 2; distance += spacing)
        {
            painter.drawEllipse(pointAt(distance), 1.65, 1.65);
        }
        if (span.front < 1)
        {
            const qreal tipRadius = std::min<qreal>(2.45, width);
            painter.drawEllipse(pointAt(span.forward ? right : left), tipRadius, tipRadius);
        }
    }
};

class NodeButton final : public QPushButton
{
public:
    using QPushButton::QPushButton;

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        press = event->position();
        QPushButton::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!isDown() || (event->position() - press).manhattanLength() < QApplication::startDragDistance())
        {
            QPushButton::mouseMoveEvent(event);
            return;
        }

        setDown(false);
        QDrag drag(this);
        auto* mime = new QMimeData;
        mime->setData(nodeMime, "node");
        drag.setMimeData(mime);
        drag.exec(Qt::CopyAction);
    }

private:
    QPointF press;
};

class GraphView final : public QGraphicsView
{
public:
    bool placing = false;
    bool editing = false;
    std::function<void(QPointF)> addNode;
    std::function<void()> cancel;
    std::function<void(qreal)> labelScaleChanged;

    explicit GraphView(QGraphicsScene* scene) : QGraphicsView(scene)
    {
        setAcceptDrops(true);
        setRenderHint(QPainter::Antialiasing);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setAlignment(Qt::AlignCenter);
        setTransformationAnchor(NoAnchor);
        setResizeAnchor(NoAnchor);
        setMinimumSize(380, 300);
        viewport()->grabGesture(Qt::PinchGesture);
    }

    qreal channelLabelScale() const
    {
        const double zoomedIn = std::max(1.0, zoom);
        const double screenScale = std::max(.85, 1.0 - .1 * (zoomedIn - 1.0));
        return screenScale / zoomedIn; // компенсируем зум и немного уменьшаем плашку
    }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (editing && event->mimeData()->hasFormat(nodeMime))
        {
            event->acceptProposedAction();
        }
    }

    void dragMoveEvent(QDragMoveEvent* event) override
    {
        if (editing && event->mimeData()->hasFormat(nodeMime))
        {
            event->acceptProposedAction();
        }
        else
        {
            event->ignore();
        }
    }

    void dropEvent(QDropEvent* event) override
    {
        const QPointF position = mapToScene(event->position().toPoint());
        if (editing && event->mimeData()->hasFormat(nodeMime))
        {
            addNode(position);
            event->acceptProposedAction();
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        const QPoint point = event->position().toPoint();
        if (panButton != Qt::NoButton)
        {
            event->accept();
            return;
        }
        if (event->button() == Qt::MiddleButton ||
            (event->button() == Qt::LeftButton && !itemAt(point)))
        {
            const QPointF position = mapToScene(point);
            if (event->button() == Qt::LeftButton && placing)
            {
                addNode(position);
            }
            else
            {
                panButton = event->button();
                lastPan = point;
                viewport()->setCursor(Qt::ClosedHandCursor);
            }
            event->accept();
            return;
        }
        QGraphicsView::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (panButton != Qt::NoButton)
        {
            const QPoint point = event->position().toPoint();
            panBy(point - lastPan);
            lastPan = point;
            event->accept();
            return;
        }
        QGraphicsView::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == panButton)
        {
            panBy(event->position().toPoint() - lastPan);
            endPan();
            event->accept();
            return;
        }
        QGraphicsView::mouseReleaseEvent(event);
    }

    void wheelEvent(QWheelEvent* event) override
    {
        const QPoint pixels = event->pixelDelta();
        const QPoint angle = event->angleDelta();
        const bool scrollingTouchpad = event->device()->type() == QInputDevice::DeviceType::TouchPad;
        if (scrollingTouchpad && !event->modifiers().testFlag(Qt::ControlModifier))
        {
            panBy(pixels.isNull() ? angle / 8 : pixels);
        }
        else if (angle.y() != 0 || pixels.y() != 0)
        {
            const double steps = angle.y() != 0 ? angle.y() / 120.0 : pixels.y() / 60.0;
            zoomAt(event->position().toPoint(), std::pow(1.2, steps));
        }
        event->accept();
    }

    bool viewportEvent(QEvent* event) override
    {
        if (event->type() == QEvent::NativeGesture)
        {
            auto* native = static_cast<QNativeGestureEvent*>(event);
            if (native->gestureType() == Qt::ZoomNativeGesture)
            {
                zoomAt(native->position().toPoint(), 1 + native->value());
                native->accept();
                return true;
            }
        }
        else if (event->type() == QEvent::Gesture)
        {
            auto* gesture = static_cast<QGestureEvent*>(event);
            if (auto* pinch = static_cast<QPinchGesture*>(gesture->gesture(Qt::PinchGesture)))
            {
                if (pinch->state() == Qt::GestureStarted)
                {
                    lastPinchScale = 1;
                }
                if (pinch->changeFlags().testFlag(QPinchGesture::ScaleFactorChanged) && pinch->totalScaleFactor() > 0)
                {
                    const QPoint center = pinch->hasHotSpot()
                        ? viewport()->mapFromGlobal(pinch->hotSpot().toPoint())
                        : viewport()->rect().center();
                    zoomAt(center, pinch->totalScaleFactor() / lastPinchScale);
                    lastPinchScale = pinch->totalScaleFactor();
                }
                gesture->accept(pinch);
                return true;
            }
        }
        else if (event->type() == QEvent::UngrabMouse && panButton != Qt::NoButton)
        {
            endPan();
        }
        return QGraphicsView::viewportEvent(event);
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        if (event->key() == Qt::Key_Escape)
        {
            cancel();
            return;
        }
        QGraphicsView::keyPressEvent(event);
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QGraphicsView::resizeEvent(event);
        updateCamera();
    }

    void drawBackground(QPainter* painter, const QRectF& rect) override
    {
        painter->fillRect(rect, background);
        painter->setPen(QColor("#443b34"));
        constexpr int step = 24;
        const qreal left = std::ceil(rect.left() / step) * step;
        const qreal top = std::ceil(rect.top() / step) * step;
        for (qreal x = left; x <= rect.right(); x += step)
        {
            for (qreal y = top; y <= rect.bottom(); y += step)
            {
                painter->drawPoint(QPointF(x, y));
            }
        }
    }

private:
    static constexpr QRectF startingView{0, 0, 1100, 680};
    QPointF cameraCenter = startingView.center();
    QPoint lastPan;
    Qt::MouseButton panButton = Qt::NoButton;
    double zoom = 1;
    double lastPinchScale = 1;

    void updateCamera()
    {
        const double fit = std::min(viewport()->width() / startingView.width(), viewport()->height() / startingView.height());
        if (fit <= 0)
        {
            return;
        }

        const double scale = fit * zoom;
        const double width = viewport()->width() / scale;
        const double height = viewport()->height() / scale;
        // Keep Qt's internal integer scroll positions close to zero even far from the origin.
        setSceneRect(cameraCenter.x() - width, cameraCenter.y() - height, 2 * width, 2 * height);
        QTransform camera = QTransform::fromScale(scale, scale);
        camera.translate(-cameraCenter.x(), -cameraCenter.y());
        setTransform(camera);
        centerOn(cameraCenter);
    }

    void zoomAt(QPoint point, double factor)
    {
        if (!std::isfinite(factor) || factor <= 0)
        {
            return;
        }
        const double next = std::clamp(zoom * factor, .55, 6.0);
        if (next == zoom)
        {
            return;
        }

        const QPointF anchor = mapToScene(point);
        cameraCenter = anchor + (cameraCenter - anchor) * (zoom / next);
        zoom = next;
        updateCamera();
        if (labelScaleChanged)
        {
            labelScaleChanged(channelLabelScale());
        }
    }

    void panBy(QPoint delta)
    {
        if (!delta.isNull())
        {
            cameraCenter -= QPointF(delta) / transform().m11();
            updateCamera();
        }
    }

    void endPan()
    {
        panButton = Qt::NoButton;
        if (placing)
        {
            viewport()->setCursor(Qt::CrossCursor);
        }
        else
        {
            viewport()->unsetCursor();
        }
    }
};

using ChannelKey = std::pair<std::size_t, std::size_t>;

ChannelKey channelKey(std::size_t from, std::size_t to)
{
    return {std::min(from, to), std::max(from, to)};
}

struct Flow
{
    ChannelKey channel;
    bool forward;
    double starts;
    double delay;
    double duration;
    double rate;

    std::optional<WaterSpan> waterAt(double time) const
    {
        const double sinceStart = time - starts;
        const double front = std::clamp(sinceStart / delay, 0.0, 1.0);
        const double tail = std::clamp((sinceStart - duration) / delay, 0.0, 1.0);
        if (front <= tail)
        {
            return std::nullopt;
        }
        return WaterSpan{forward, tail, front};
    }
};

class Editor final : public QWidget
{
public:
    Editor()
    {
        setObjectName("window");
        setWindowTitle("Передача файла по сети");
        resize(1340, 830);
        setMinimumSize(930, 610);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(24, 20, 24, 20);
        layout->setSpacing(16);

        auto* title = new QLabel("Карта сети");
        title->setObjectName("title");
        layout->addWidget(title);

        auto* controls = new QFrame;
        controls->setObjectName("controls");
        auto* toolbar = new QHBoxLayout(controls);
        toolbar->setContentsMargins(16, 11, 16, 11);
        toolbar->setSpacing(12);
        endpointLabel = new QLabel;
        endpointLabel->setObjectName("endpoints");
        toolbar->addWidget(endpointLabel);
        toolbar->addStretch();

        toolbar->addWidget(new QLabel("Файл, МБ"));
        size = new QuantityField;
        size->setDecimals(6);
        size->setRange(0.000001, 1.0e12);
        size->setValue(100);
        size->setMinimumWidth(132);
        toolbar->addWidget(size);

        calculate = new QPushButton("Рассчитать");
        run = new QPushButton("Запустить");
        run->setObjectName("run");
        run->setEnabled(false);
        toolbar->addWidget(calculate);
        toolbar->addWidget(run);
        layout->addWidget(controls);

        auto* body = new QHBoxLayout;
        body->setSpacing(16);

        auto* network = new QFrame;
        network->setObjectName("network");
        auto* networkLayout = new QVBoxLayout(network);
        networkLayout->setContentsMargins(14, 11, 14, 13);
        networkLayout->setSpacing(10);
        auto* networkHeader = new QHBoxLayout;
        auto* networkHeading = new QLabel("Топология");
        networkHeading->setObjectName("heading");
        networkHeader->addWidget(networkHeading);
        networkCount = new QLabel;
        networkCount->setObjectName("muted");
        networkHeader->addWidget(networkCount);
        networkHeader->addStretch();
        auto* add = new NodeButton("+ Узел");
        add->setToolTip("Перетащите на поле или нажмите и укажите место");
        add->hide();
        networkHeader->addWidget(add);
        auto* clear = new QPushButton("Очистить");
        clear->hide();
        networkHeader->addWidget(clear);
        auto* edit = new QPushButton("Редактор сети");
        edit->setObjectName("edit");
        edit->setCheckable(true);
        networkHeader->addWidget(edit);
        networkLayout->addLayout(networkHeader);

        auto* scene = new QGraphicsScene(this);
        view = new GraphView(scene);
        networkLayout->addWidget(view, 1);
        legend = new QLabel("На канале: пропускная способность · задержка");
        legend->setObjectName("muted");
        networkLayout->addWidget(legend);
        body->addWidget(network, 1);

        auto* side = new QFrame;
        side->setObjectName("side");
        side->setFixedWidth(316);
        auto* sideLayout = new QVBoxLayout(side);
        sideLayout->setContentsMargins(0, 0, 0, 0);
        sidebar = new QStackedWidget;
        sidebar->setObjectName("sidebar");
        sideLayout->addWidget(sidebar);
        routePage = new QWidget;
        sidebar->addWidget(routePage);
        inspector = new ChannelInspector;
        sidebar->addWidget(inspector);
        connect(inspector->backButton(), &QPushButton::clicked, this, [this] { showRoutes(); });
        auto* routeLayout = new QVBoxLayout(routePage);
        routeLayout->setContentsMargins(15, 15, 15, 15);
        routeLayout->setSpacing(11);
        auto* heading = new QLabel("Маршруты");
        heading->setObjectName("heading");
        routeLayout->addWidget(heading);

        auto* summary = new QFrame;
        summary->setObjectName("summary");
        auto* summaryLayout = new QVBoxLayout(summary);
        summaryLayout->setContentsMargins(13, 9, 13, 10);
        summaryLayout->setSpacing(2);
        auto* summaryLabel = new QLabel("Время доставки");
        summaryLabel->setObjectName("muted");
        summaryLayout->addWidget(summaryLabel);
        deliveryTime = new QLabel("—");
        deliveryTime->setObjectName("deliveryTime");
        summaryLayout->addWidget(deliveryTime);
        routeLayout->addWidget(summary);

        routes = new QListWidget;
        routes->setSelectionMode(QAbstractItemView::SingleSelection);
        routes->setWordWrap(true);
        routes->setTextElideMode(Qt::ElideNone);
        routes->setSpacing(3);
        routeLayout->addWidget(routes, 1);
        body->addWidget(side);
        layout->addLayout(body, 1);

        message = new QLabel;
        message->setObjectName("message");
        layout->addWidget(message);

        view->addNode = [this](QPointF position) { addNode(position); };
        view->labelScaleChanged = [this](qreal scale) {
            for (const decltype(channels)::value_type& entry : channels)
            {
                entry.second->setLabelScale(scale);
            }
        };
        view->cancel = [this] {
            cancelTool();
            message->clear();
        };
        connect(edit, &QPushButton::toggled, this, [this, edit, add, clear](bool enabled) {
            cancelTool();
            if (timer.isActive())
            {
                stop();
            }
            view->editing = enabled;
            for (auto* node : nodes)
            {
                node->setEditing(enabled);
            }
            if (enabled)
            {
                showRoutes();
            }
            add->setVisible(enabled);
            clear->setVisible(enabled);
            edit->setText(enabled ? "Готово" : "Редактор сети");
            calculate->setEnabled(!enabled);
            run->setEnabled(!enabled && !flows.empty());
            legend->setText(enabled ? "Узел — добавить ребро · канал — изменить параметры"
                                    : "На канале: пропускная способность · задержка");
            message->setText(enabled ? "Редактирование сети" : QString());
        });
        connect(clear, &QPushButton::clicked, this, [this] {
            if (nodes.empty())
            {
                return;
            }
            QMessageBox dialog(QMessageBox::Question, "Редактор сети", "Очистить схему сети?",
                               QMessageBox::Yes | QMessageBox::Cancel, this);
            dialog.button(QMessageBox::Yes)->setText("Очистить");
            dialog.button(QMessageBox::Cancel)->setText("Отмена");
            dialog.setDefaultButton(QMessageBox::Cancel);
            if (dialog.exec() != QMessageBox::Yes)
            {
                return;
            }
            cancelTool();
            invalidate();
            channels.clear();
            nodes.clear();
            view->scene()->clear();
            sender.reset();
            receiver.reset();
            updateRoles();
            updateNetworkCount();
            message->setText("Добавьте узел");
        });
        connect(add, &QPushButton::clicked, this, [this] {
            cancelTool();
            view->placing = true;
            view->viewport()->setCursor(Qt::CrossCursor);
            view->setFocus();
            message->setText("Укажите место для узла");
        });
        connect(size, &QDoubleSpinBox::valueChanged, this, [this] { invalidate(); });
        connect(calculate, &QPushButton::clicked, this, [this] { calculatePlan(); });
        connect(run, &QPushButton::clicked, this, [this] { start(); });
        connect(routes, &QListWidget::currentRowChanged, this, [this](int row) { highlight(row); });
        timer.setInterval(16);
        timer.setTimerType(Qt::PreciseTimer);
        connect(&timer, &QTimer::timeout, this, [this] { animate(); });
        loadExample();
        updateRoles();
        message->setText("Нажмите «Рассчитать»");
        calculate->setFocus();
    }

private:
    GraphView* view;
    QLabel* endpointLabel;
    QLabel* networkCount;
    QLabel* legend;
    QLabel* deliveryTime;
    QLabel* message;
    QDoubleSpinBox* size;
    QPushButton* calculate;
    QPushButton* run;
    QListWidget* routes;
    QStackedWidget* sidebar;
    QWidget* routePage;
    ChannelInspector* inspector;
    std::optional<ChannelKey> inspectedChannel;
    std::optional<double> modelTime;
    double animationPhase = 0;
    std::vector<NodeItem*> nodes;
    std::map<ChannelKey, ChannelItem*> channels;
    std::optional<std::size_t> sender;
    std::optional<std::size_t> receiver;
    std::optional<std::size_t> pending;
    std::vector<std::vector<Flow>> flows;
    double finish = 0;
    double playbackSeconds = 0;
    QTimer timer;
    QElapsedTimer elapsed;

    void updateNetworkCount()
    {
        networkCount->setText(QString("%1 узлов · %2 каналов").arg(nodes.size()).arg(channels.size()));
    }

    void loadExample()
    {
        for (const QPointF position : {QPointF(85, 315), QPointF(550, 215), QPointF(550, 400),
                                      QPointF(303, 105), QPointF(550, 65), QPointF(797, 105),
                                      QPointF(1015, 315), QPointF(215, 506), QPointF(376, 572),
                                      QPointF(550, 615), QPointF(724, 572), QPointF(885, 506),
                                      QPointF(236, 328), QPointF(387, 328), QPointF(713, 328),
                                      QPointF(864, 328), QPointF(672, 508)})
        {
            addNode(position);
        }
        // Первый маршрут занимает 10 МБ/с на B—C, оставляя 4 МБ/с для встречного.
        addChannel({0, 1}, {1, 10});
        addChannel({0, 2}, {2, 4});
        addChannel({1, 2}, {2, 14});
        addChannel({1, 6}, {2, 4});
        addChannel({2, 6}, {1, 10});

        addChannel({0, 3}, {3, 5});
        addChannel({3, 4}, {2, 5});
        addChannel({4, 5}, {2, 5});
        addChannel({5, 6}, {3, 5});
        addChannel({1, 4}, {8, 1});

        // Нижний обход и перемычка к C.
        addChannel({0, 7}, {3, 3});
        addChannel({7, 8}, {2, 3});
        addChannel({8, 9}, {4, 2});
        addChannel({9, 10}, {2, 4});
        addChannel({10, 11}, {3, 4});
        addChannel({6, 11}, {2, 4});
        addChannel({2, 16}, {3, 2});
        addChannel({9, 16}, {2, 3});

        // Дополнительные подходы к B с обеих сторон.
        addChannel({0, 12}, {4, 4});
        addChannel({12, 13}, {2, 6});
        addChannel({1, 13}, {3, 4});
        addChannel({1, 14}, {3, 3});
        addChannel({14, 15}, {2, 5});
        addChannel({6, 15}, {4, 3});
        sender = 0;
        receiver = 6;
    }

    void addChannel(ChannelKey key, ChannelData data = {1.0, 10.0})
    {
        auto* channel = new ChannelItem(*nodes[key.first], *nodes[key.second]);
        channel->channel = data;
        channel->setLabelScale(view->channelLabelScale());
        channel->refreshLabel();
        channels.emplace(key, channel);
        view->scene()->addItem(channel);
        channel->clicked = [this, key, channel] {
            if (view->editing)
            {
                editChannel(*channel);
            }
            else
            {
                inspectChannel(key);
            }
        };
        updateNetworkCount();
        invalidate();
    }

    void addNode(QPointF position)
    {
        cancelTool();
        auto* node = new NodeItem(nodes.size());
        nodes.push_back(node);
        node->setEditing(view->editing);
        view->scene()->addItem(node);
        node->setPos(position);
        node->moved = [this, node] {
            for (auto& [key, channel] : channels)
            {
                if (key.first == node->index || key.second == node->index)
                {
                    channel->updatePosition();
                }
            }
        };
        node->clicked = [this, node](QPoint position) { clickNode(*node, position); };
        updateNetworkCount();
        invalidate();
    }

    void clickNode(NodeItem& node, QPoint position)
    {
        if (pending)
        {
            if (*pending == node.index)
            {
                cancelTool();
                message->clear();
                return;
            }

            const ChannelKey key = channelKey(*pending, node.index);
            cancelTool();
            const auto existing = channels.find(key);
            if (existing != channels.end())
            {
                editChannel(*existing->second);
                return;
            }

            addChannel(key);
            return;
        }

        cancelTool();
        QMenu menu(this);
        const auto* from = menu.addAction("Отправитель");
        const auto* to = menu.addAction("Получатель");
        QAction* add = nullptr;
        if (view->editing)
        {
            menu.addSeparator();
            add = menu.addAction("Добавить ребро");
        }
        const auto* chosen = menu.exec(position);
        if (chosen && chosen == add)
        {
            pending = node.index;
            node.connecting = true;
            node.update();
            message->setText("Выберите второй узел");
            view->setFocus();
        }
        else if (chosen == from || chosen == to)
        {
            (chosen == from ? sender : receiver) = node.index;
            updateRoles();
            invalidate();
        }
    }

    void cancelTool()
    {
        view->placing = false;
        view->viewport()->unsetCursor();
        if (pending)
        {
            auto* node = nodes[*pending];
            node->connecting = false;
            node->update();
            pending.reset();
        }
    }

    void updateRoles()
    {
        const auto label = [](const std::optional<std::size_t>& index) {
            return index ? nodeName(*index) : QString("—");
        };
        endpointLabel->setText(QString("Отправитель %1   ·   Получатель %2").arg(label(sender), label(receiver)));
        for (auto* node : nodes)
        {
            node->sender = sender == node->index;
            node->receiver = receiver == node->index;
            node->update();
        }
    }

    void showRoutes()
    {
        if (inspectedChannel)
        {
            channels.at(*inspectedChannel)->setInspected(false);
            inspectedChannel.reset();
        }
        sidebar->setCurrentWidget(routePage);
    }

    void inspectChannel(ChannelKey key)
    {
        if (inspectedChannel != key)
        {
            showRoutes();
            inspectedChannel = key;
        }
        auto* channel = channels.at(key);
        channel->setInspected(true);
        inspector->setChannel(nodeName(key.first), nodeName(key.second), channel->channel.capacity, channel->channel.delay);
        updateInspector();
        sidebar->setCurrentWidget(inspector);
    }

    void updateInspector()
    {
        if (!inspectedChannel)
        {
            return;
        }
        auto* channel = channels.at(*inspectedChannel);
        if (!modelTime)
        {
            inspector->setTraffic(std::nullopt, 0);
            channel->setUsage(std::nullopt);
            return;
        }

        ChannelTraffic traffic;
        for (const auto& route : flows)
        {
            for (const auto& step : route)
            {
                const double arrives = step.starts + step.delay / 2;
                if (step.channel == *inspectedChannel && *modelTime >= arrives && *modelTime < arrives + step.duration)
                {
                    (step.forward ? traffic.forward : traffic.backward) += step.rate;
                }
            }
        }

        const double load = (traffic.forward + traffic.backward) / channel->channel.capacity;
        channel->setUsage(static_cast<int>(std::lround(std::clamp(load, 0.0, 1.0) * 100)));
        inspector->setTraffic(traffic, animationPhase);
    }

    void editChannel(ChannelItem& channel)
    {
        QDialog dialog(this);
        dialog.setWindowTitle(QString("%1 — %2").arg(nodeName(channel.first.index), nodeName(channel.second.index)));
        auto* form = new QFormLayout(&dialog);
        const auto field = [form](const QString& label, double value) {
            auto* spin = new QuantityField;
            spin->setDecimals(6);
            spin->setRange(0.000001, 1.0e9);
            spin->setValue(value);
            form->addRow(label, spin);
            return spin;
        };
        auto* delay = field("Задержка, с", channel.channel.delay);
        auto* capacity = field("Проп. способность, МБ/с", channel.channel.capacity);
        auto* buttons = new QDialogButtonBox;
        buttons->addButton("Сохранить", QDialogButtonBox::AcceptRole);
        buttons->addButton("Отмена", QDialogButtonBox::RejectRole);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted)
        {
            channel.channel = {delay->value(), capacity->value()};
            channel.refreshLabel();
            invalidate();
        }
    }

    void invalidate()
    {
        stop();
        flows.clear();
        routes->clear();
        highlight(-1);
        run->setEnabled(false);
        deliveryTime->setText("—");
        message->clear();
    }

    void calculatePlan()
    {
        cancelTool();
        invalidate();
        if (!sender || !receiver)
        {
            message->setText("Выберите отправителя и получателя");
            return;
        }

        try
        {
            Network network(nodes.size());
            for (const auto& [key, channel] : channels)
            {
                network.add_edge(key.first, key.second, channel->channel);
            }
            const DeliveryPlan plan = plan_routes(network, *sender, *receiver, size->value());
            if (plan.status == PlanStatus::no_route)
            {
                message->setText("Маршрут не найден");
                return;
            }
            if (plan.status == PlanStatus::already_delivered)
            {
                deliveryTime->setText("0 с");
                message->setText("Файл уже у получателя");
                return;
            }

            finish = 0;
            std::size_t index = 0;
            std::unique_ptr<IEnumerator<Route>> route(plan.routes.GetEnumerator());
            while (route->MoveNext())
            {
                const Route& current = route->Current();
                const double amount = plan.parts[index++];
                const double duration = amount / current.C;
                finish = std::max(finish, current.D + duration);
                QStringList path{nodeName(*sender)};
                double offset = 0;
                auto& steps = flows.emplace_back();
                std::unique_ptr<IEnumerator<EdgePosition>> edges(current.route.GetEnumerator());
                while (edges->MoveNext())
                {
                    const auto& pos = edges->Current();
                    const auto& edge = network.get_edges(pos.node_index).Get(pos.edge_index);
                    const ChannelKey key = channelKey(pos.node_index, edge.to_node);
                    steps.push_back({key, pos.node_index == key.first, offset, edge.weight.delay, duration, current.C});
                    offset += edge.weight.delay;
                    path.append(nodeName(edge.to_node));
                }
                auto* item = new QListWidgetItem(
                    QString("%1\n%2 МБ · %3 МБ/с · %4 с")
                        .arg(path.join(" → "), number(amount), number(current.C), number(current.D + duration)),
                    routes);
                item->setToolTip(QString("%1\nЗадержка %2 с · доставка %3 с")
                    .arg(path.join(" → "), number(current.D), number(current.D + duration)));
            }

            run->setEnabled(true);
            deliveryTime->setText(QString("%1 с").arg(number(finish)));
            message->setText("План готов");
        }
        catch (const std::exception&)
        {
            invalidate();
            message->setText("Ошибка расчёта");
        }
    }

    void highlight(int row)
    {
        for (const auto& [key, channel] : channels)
        {
            channel->highlighted = false;
            channel->update();
        }
        if (row >= 0 && static_cast<std::size_t>(row) < flows.size())
        {
            for (const auto& step : flows[row])
            {
                auto* channel = channels.at(step.channel);
                channel->highlighted = true;
                channel->update();
            }
        }
    }

    void start()
    {
        if (timer.isActive())
        {
            stop();
            message->setText(QString("Доставка за %1 с").arg(number(finish)));
            return;
        }

        playbackSeconds = std::clamp(finish, 2.0, 12.0);
        elapsed.start();
        run->setText("Остановить");
        timer.start();
        animate();
    }

    void stop()
    {
        timer.stop();
        modelTime.reset();
        animationPhase = 0;
        updateInspector();
        run->setText("Запустить");
        for (const auto& [key, channel] : channels)
        {
            channel->setFlow({}, 0);
        }
    }

    void animate()
    {
        const double seconds = elapsed.elapsed() / 1000.0;
        if (seconds >= playbackSeconds)
        {
            stop();
            modelTime = finish;
            updateInspector();
            message->setText(QString("Доставлено · %1 с").arg(number(finish)));
            return;
        }

        const double time = finish * seconds / playbackSeconds;
        std::map<ChannelKey, std::vector<WaterSpan>> active;
        for (const auto& path : flows)
        {
            for (const auto& step : path)
            {
                if (const auto span = step.waterAt(time))
                {
                    active[step.channel].push_back(*span);
                }
            }
        }

        const double phase = seconds * 58;
        modelTime = time;
        animationPhase = seconds * 100;
        updateInspector();
        for (const auto& [key, channel] : channels)
        {
            const auto found = active.find(key);
            channel->setFlow(found == active.end() ? std::vector<WaterSpan>{} : std::move(found->second), phase);
        }
        message->setText(QString("Передача · %1 / %2 с").arg(number(time), number(finish)));
    }
};

void configureAppearance(QApplication& app)
{
    app.setStyle("Fusion");
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#18191a"));
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, QColor("#252424"));
    palette.setColor(QPalette::AlternateBase, QColor("#2c2724"));
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, QColor("#2b2826"));
    palette.setColor(QPalette::ButtonText, text);
    palette.setColor(QPalette::Highlight, QColor("#674c38"));
    palette.setColor(QPalette::HighlightedText, QColor("#fff0df"));
    palette.setColor(QPalette::ToolTipBase, QColor("#282522"));
    palette.setColor(QPalette::ToolTipText, text);
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#83786e"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#938579"));
    app.setPalette(palette);

    app.setStyleSheet(R"(
        QWidget { color: #f0e7dc; font-size: 14px; }
        QWidget#window, QDialog, QMessageBox { background: #18191a; }
        QFrame#controls, QFrame#network, QFrame#side {
            background: #222121; border: 1px solid #433b35; border-radius: 12px;
        }
        QLabel#title { font-size: 27px; font-weight: 700; }
        QLabel#heading { font-size: 19px; font-weight: 650; }
        QLabel#muted, QLabel#message { color: #b6a596; font-size: 13px; }
        QLabel#direction { color: #ffd09a; font-weight: 650; }
        QLabel#endpoints { font-weight: 600; color: #e7cbaf; }
        QFrame#summary { background: #2e2724; border: 1px solid #4f4036; border-radius: 8px; }
        QFrame#divider { background: #4a4036; }
        QLabel#deliveryTime, QLabel#channelLoad { font-size: 27px; font-weight: 700; color: #ffd09a; }
        QGraphicsView { border: 1px solid #443c34; border-radius: 7px; background: #1e1f20; }
        QPushButton, QDoubleSpinBox {
            background: #2d2926; border: 1px solid #514437; border-radius: 7px;
            min-height: 26px; padding: 8px 13px; font-weight: 600;
        }
        QPushButton:hover { background: #3c322b; border-color: #89684f; }
        QPushButton:focus, QDoubleSpinBox:focus { border-color: #d59b6f; }
        QPushButton#back { min-height: 16px; padding: 5px 10px; color: #dfbd9c; }
        QPushButton#edit:checked { background: #45352b; border-color: #d59b6f; }
        QPushButton#run:enabled { background: #e5a673; color: #251814; border-color: #e5a673; }
        QPushButton#run:hover:enabled { background: #f0bd94; }
        QPushButton:disabled { background: #272423; color: #8e8073; border-color: #3d352f; }
        QListWidget { background: transparent; border: none; outline: none; }
        QListWidget::item {
            background: #2a2725; border: 1px solid #44392f;
            border-radius: 7px; padding: 9px 10px;
        }
        QListWidget::item:hover { background: #362e28; }
        QListWidget::item:selected { background: #44332a; border-color: #9c704f; color: #fff0df; }
        QMenu, QToolTip { background: #2b2724; color: #f0e7dc; border: 1px solid #5a493c; }
        QMenu::item { padding: 9px 20px; }
        QMenu::item:selected { background: #49372b; }
    )");
}
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Russian, QLocale::Russia));
    configureAppearance(app);
    Editor editor;
    editor.show();
    return app.exec();
}
