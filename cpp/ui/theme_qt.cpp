#include "theme_qt.hpp"
#include "theme.hpp"

#include <QDir>
#include <QFileInfo>

namespace doodle::ui {

ThemeQt::ThemeQt(QObject* parent) : QObject(parent) {
    connect(&watcher_, &QFileSystemWatcher::fileChanged, this, [this]() {
        reload();
        armWatcher();
    });
    connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, [this]() {
        reload();
        armWatcher();
    });
    reload();
    armWatcher();
}

void ThemeQt::armWatcher() {
    if (!watcher_.files().isEmpty()) watcher_.removePaths(watcher_.files());
    if (!watcher_.directories().isEmpty()) watcher_.removePaths(watcher_.directories());

    QString home = QString::fromStdString(doodle::user_home().string());
    const QStringList candidates = {
        home + "/.local/state/omarchy/current/theme/colors.toml",
        home + "/.config/omarchy/current/theme/colors.toml",
    };
    for (const QString& p : candidates) {
        QFileInfo fi(p);
        if (fi.exists()) {
            watcher_.addPath(p);
            watcher_.addPath(fi.absolutePath());
            return;
        }
    }
    for (const QString& dir : {home + "/.local/state/omarchy/current/theme",
                               home + "/.local/state/omarchy/current",
                               home + "/.local/state/omarchy",
                               home + "/.local/state"}) {
        if (QDir(dir).exists()) {
            watcher_.addPath(dir);
            return;
        }
    }
}

void ThemeQt::reload() {
    std::string hex = doodle::device_theme();
    if (hex.size() == 30) {
        auto col = [&](size_t off) {
            return QColor("#" + QString::fromStdString(hex.substr(off, 6)));
        };
        background_ = col(0);
        foreground_ = col(6);
        accent_ = col(12);
        green_ = col(18);
        warn_ = col(24);
    } else {
        background_ = QColor("#14161f");
        foreground_ = QColor("#e2e8fa");
        accent_ = QColor("#82b1ff");
        green_ = QColor("#9bd8a2");
        warn_ = QColor("#f58098");
    }

    int bgLum = background_.red() * 299 + background_.green() * 587 + background_.blue() * 114;
    light_ = bgLum > 128000;

    int acLum = accent_.red() * 299 + accent_.green() * 587 + accent_.blue() * 114;
    accentForeground_ = (acLum > 145000) ? QColor("#11131a") : QColor("#ffffff");

    emit changed();
}

}  // namespace doodle::ui
