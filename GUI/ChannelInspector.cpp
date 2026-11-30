#include "ChannelInspector.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace
{
QString format(double value)
{
    return QLocale().toString(value, 'g', 4);
}
}

class ChannelInspector::LoadBar final : public QWidget
{
public:
    LoadBar()
    {
        setFixedHeight(10);
        setAccessibleName("Доли общей пропускной способности");
    }

    void setLoad(double forward, double backward, double capacity)
    {
        first = std::clamp(forward / capacity, 0.0, 1.0);
        second = std::clamp(backward / capacity, 0.0, 1.0 - first);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath track;
        track.addRoundedRect(QRectF(rect()), 5, 5);
        painter.fillPath(track, QColor("#3b342f"));
        painter.setClipPath(track);
        painter.fillRect(QRectF(0, 0, width() * first, height()), QColor("#e6a776"));
        painter.fillRect(QRectF(width() * first, 0, width() * second, height()), QColor("#a96f4b"));
    }

private:
    double first = 0;
    double second = 0;
};

class ChannelInspector::Lane final : public QWidget
{
public:
    explicit Lane(bool forward) : sign(forward ? 1 : -1)
    {
        setFixedHeight(34);
    }

    void setActivity(double fraction, double phase)
    {
        spacing = 65 - 30 * std::clamp(fraction, 0.0, 1.0);
        offset = std::fmod(phase, spacing);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(QColor("#342921"));
        painter.setPen(QColor("#5c483a"));
        painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 7, 7);

        const double middle = height() / 2.0;
        const double left = 12;
        const double right = width() - 12;
        painter.setPen(QPen(QColor("#d49058"), 2, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(left, middle), QPointF(right, middle));
        painter.setClipRect(QRectF(left + 4, 0, right - left - 8, height()));
        painter.setPen(QPen(QColor("#ffd9a9"), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (double x = left + (sign == 1 ? offset : spacing - offset); x < right + 4; x += spacing)
        {
            QPainterPath arrow;
            arrow.moveTo(x - sign * 4, middle - 4);
            arrow.lineTo(x, middle);
            arrow.lineTo(x - sign * 4, middle + 4);
            painter.drawPath(arrow);
        }
    }

private:
    const int sign;
    double spacing = 55;
    double offset = 0;
};

ChannelInspector::ChannelInspector(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    back = new QPushButton("‹ Маршруты");
    back->setObjectName("back");
    layout->addWidget(back, 0, Qt::AlignLeft);

    title = new QLabel;
    title->setObjectName("heading");
    layout->addWidget(title);
    limits = new QLabel;
    limits->setObjectName("muted");
    limits->setWordWrap(true);
    layout->addWidget(limits);

    auto* divider = new QFrame;
    divider->setObjectName("divider");
    divider->setFixedHeight(1);
    layout->addWidget(divider);

    liveReadout = new QWidget;
    auto* details = new QVBoxLayout(liveReadout);
    details->setContentsMargins(0, 0, 0, 0);
    details->setSpacing(13);

    auto* label = new QLabel("Текущая нагрузка");
    label->setObjectName("muted");
    label->setToolTip("Скорость данных, проходящих через середину канала сейчас");
    details->addWidget(label);
    load = new QLabel;
    load->setObjectName("channelLoad");
    details->addWidget(load);
    bar = new LoadBar;
    details->addWidget(bar);

    auto makeDirection = [details](bool isForward) {
        auto* row = new QWidget;
        auto* column = new QVBoxLayout(row);
        column->setContentsMargins(0, 7, 0, 0);
        column->setSpacing(7);
        auto* labels = new QHBoxLayout;
        auto* name = new QLabel;
        name->setObjectName("direction");
        auto* rate = new QLabel;
        rate->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        labels->addWidget(name);
        labels->addWidget(rate, 1);
        column->addLayout(labels);
        auto* lane = new Lane(isForward);
        column->addWidget(lane);
        details->addWidget(row);
        return Direction{row, name, rate, lane};
    };

    forward = makeDirection(true);
    backward = makeDirection(false);
    freeCapacity = new QLabel;
    freeCapacity->setObjectName("muted");
    details->addWidget(freeCapacity);
    layout->addWidget(liveReadout);
    layout->addStretch(1);
    liveReadout->hide();
}

QPushButton* ChannelInspector::backButton() const
{
    return back;
}

void ChannelInspector::setChannel(const QString& first, const QString& second, double maxRate, double delay)
{
    capacity = maxRate;
    title->setText(QString("Канал %1–%2").arg(first, second));
    limits->setText(QString("%1 МБ/с · задержка %2 с").arg(format(capacity), format(delay)));
    forward.name->setText(QString("%1 → %2").arg(first, second));
    backward.name->setText(QString("%1 → %2").arg(second, first));
}

void ChannelInspector::setTraffic(std::optional<ChannelTraffic> traffic, double phase)
{
    liveReadout->setVisible(traffic.has_value());
    if (!traffic)
    {
        return;
    }

    const double occupied = std::min(capacity, traffic->forward + traffic->backward);
    load->setText(QString("%1 / %2 МБ/с").arg(format(occupied), format(capacity)));
    bar->setLoad(traffic->forward, traffic->backward, capacity);
    freeCapacity->setText(QString("Свободно %1 МБ/с").arg(format(capacity - occupied)));
    const auto updateDirection = [this, phase](const Direction& direction, double speed) {
        direction.row->setVisible(speed > 0);
        if (speed > 0)
        {
            direction.rate->setText(QString("%1 МБ/с").arg(format(speed)));
            direction.lane->setActivity(speed / capacity, phase);
        }
    };
    updateDirection(forward, traffic->forward);
    updateDirection(backward, traffic->backward);
}
