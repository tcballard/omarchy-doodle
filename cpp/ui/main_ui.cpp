#include "board_canvas.hpp"
#include "doodle_bridge.hpp"
#include "theme.hpp"
#include "theme_qt.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

fs::path find_root() {
    if (const char* env = std::getenv("DOODLE_ROOT"); env && *env) {
        fs::path p(env);
        if (fs::is_regular_file(p / "assets/omarchy.json")) return p;
    }
    char buf[4096];
    ssize_t n = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fs::path dir = fs::path(buf).parent_path();
        for (int i = 0; i < 4; ++i) {
            if (fs::is_regular_file(dir / "assets/omarchy.json")) return dir;
            if (!dir.has_parent_path() || dir == dir.parent_path()) break;
            dir = dir.parent_path();
        }
    }
    return fs::current_path();
}

}  // namespace

int main(int argc, char** argv) {
    doodle::ui::DoodleBridge::Config cfg;
    cfg.root_dir = find_root();
    cfg.data_dir = doodle::user_home() / ".local/share/omarchy-whiteboard";
    cfg.port = 8772;
    if (const char* wm = std::getenv("WHITEBOARD_WHISPER_MODEL"); wm && *wm) {
        cfg.whisper_model = fs::path(wm);
    }

    bool smoke_test = false;
    bool windowed = true;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            std::cout << "usage: doodle-ui [--data DATA] [--port PORT] [--stage] [--stage-from JSON] "
                         "[--agent] [--windowed] [--smoke-test]\n";
            return 0;
        } else if (a == "--smoke-test") {
            smoke_test = true;
        } else if (a == "--windowed" || a == "--app") {
            windowed = true;
        } else if (a == "--data" && i + 1 < argc) {
            cfg.data_dir = argv[++i];
        } else if (a == "--port" && i + 1 < argc) {
            cfg.port = static_cast<uint16_t>(std::stoi(argv[++i]));
        } else if (a == "--stage") {
            cfg.stage = true;
        } else if (a == "--stage-from" && i + 1 < argc) {
            cfg.stage_from = fs::path(argv[++i]);
        } else if (a == "--agent") {
            cfg.agent = true;
        } else if (a == "--whisper-model" && i + 1 < argc) {
            cfg.whisper_model = fs::path(argv[++i]);
        }
    }
    (void)windowed;

    QQuickStyle::setStyle("Material");
    QGuiApplication app(argc, argv);
    app.setApplicationName("Doodle");
    app.setDesktopFileName("io.github.tcballard.omarchy_whiteboard");

    qmlRegisterType<doodle::ui::BoardCanvas>("Doodle", 1, 0, "BoardCanvas");

    doodle::ui::ThemeQt theme;
    doodle::ui::DoodleBridge bridge(std::move(cfg));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &bridge);
    engine.load(QUrl("qrc:/Main.qml"));

    if (engine.rootObjects().isEmpty()) {
        std::cerr << "Failed to load Doodle QML UI\n";
        return 1;
    }

    auto* win = qobject_cast<QQuickWindow*>(engine.rootObjects().first());

    // Optional offscreen screenshot capture for automated visual verification
    if (const char* shot = std::getenv("OMARCHY_LOOK_SCREENSHOT"); shot && *shot && win) {
        std::string shot_path(shot);
        if (std::getenv("DOODLE_TEST_DRAW_BUTTON")) {
            QTimer::singleShot(150, win, [win, &bridge, shot_path, &app]() {
                QMetaObject::invokeMethod(win, "openAskDialog");
                QObject* field = win->findChild<QObject*>("promptField");
                QObject* btn = win->findChild<QObject*>("submitBtn");
                if (field && btn) {
                    field->setProperty("text", "Draw the Omarchy logo in blue");
                    QMetaObject::invokeMethod(btn, "click");
                }
                QTimer::singleShot(1400, win, [win, &bridge, shot_path, &app]() {
                    QImage img = win->grabWindow();
                    img.save(QString::fromStdString(shot_path));
                    if (bridge.strokeCount() < 10) {
                        std::cerr << "FAIL: Draw button did not produce strokes (count="
                                  << bridge.strokeCount() << ")\n";
                        app.exit(1);
                    } else {
                        std::cout << "PASS: Draw button triggered real drawing ("
                                  << bridge.strokeCount() << " strokes)\n";
                        app.quit();
                    }
                });
            });
        } else {
            if (const char* demo_cmd = std::getenv("DOODLE_DEMO_DRAW"); demo_cmd && *demo_cmd) {
                bridge.submitAsk("offline", false, "", QString::fromUtf8(demo_cmd), 1, "new");
            }
            int delay_ms = std::getenv("DOODLE_DEMO_DRAW") ? 1400 : 250;
            QTimer::singleShot(delay_ms, win, [win, shot_path, &app]() {
                QImage img = win->grabWindow();
                img.save(QString::fromStdString(shot_path));
                app.quit();
            });
        }
    } else if (smoke_test) {
        QTimer::singleShot(150, &app, &QGuiApplication::quit);
    }

    return app.exec();
}
