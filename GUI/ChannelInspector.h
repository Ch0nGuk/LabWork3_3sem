#pragma once

#include <QWidget>

#include <optional>

class QLabel;
class QPushButton;
class QString;

struct ChannelTraffic
{
    double forward = 0;
    double backward = 0;
};

class ChannelInspector final : public QWidget
{
public:
    explicit ChannelInspector(QWidget* parent = nullptr);

    QPushButton* backButton() const;
    void setChannel(const QString& first, const QString& second, double capacity, double delay);
    void setTraffic(std::optional<ChannelTraffic> traffic, double phase);

private:
    class LoadBar;
    class Lane;
    struct Direction
    {
        QWidget* row;
        QLabel* name;
        QLabel* rate;
        Lane* lane;
    };

    QPushButton* back;
    QLabel* title;
    QLabel* limits;
    QLabel* load;
    QLabel* freeCapacity;
    QWidget* liveReadout;
    LoadBar* bar;
    Direction forward;
    Direction backward;
    double capacity = 0;
};
