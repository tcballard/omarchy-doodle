#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QString>

namespace doodle::ui {

class ThemeQt : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(QColor green READ green NOTIFY changed)
    Q_PROPERTY(QColor warn READ warn NOTIFY changed)
    Q_PROPERTY(bool light READ light NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)

public:
    explicit ThemeQt(QObject* parent = nullptr);

    QColor background() const { return background_; }
    QColor foreground() const { return foreground_; }
    QColor accent() const { return accent_; }
    QColor accentForeground() const { return accentForeground_; }
    QColor green() const { return green_; }
    QColor warn() const { return warn_; }
    bool light() const { return light_; }
    int radius() const { return radius_; }

    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    void armWatcher();

    QFileSystemWatcher watcher_;
    QColor background_{"#14161f"};
    QColor foreground_{"#e2e8fa"};
    QColor accent_{"#82b1ff"};
    QColor accentForeground_{"#101218"};
    QColor green_{"#9bd8a2"};
    QColor warn_{"#f58098"};
    bool light_ = false;
    int radius_ = 6;
};

}  // namespace doodle::ui
