#include "doodle_bridge.hpp"
#include "crypto.hpp"
#include "theme.hpp"

#include <QBuffer>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QMetaObject>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <fcntl.h>
#include <fstream>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace doodle::ui {

namespace {

static const char* kNightPalette[6] = {
    "#e2e8fa", "#82b1ff", "#bb9af7", "#f58098", "#ffc078", "#9bd8a2",
};
static const char* kDayPalette[6] = {
    "#273047", "#295fc0", "#7545be", "#c02e54", "#bd5a12", "#247854",
};

static const int kToolWidths[4][3] = {
    {1, 2, 4},     // fine
    {4, 6, 10},    // pen
    {14, 24, 38},  // marker
    {20, 44, 80},  // eraser
};

void paintStrokeOnPainter(QPainter& p, const doodle::Stroke& s, bool isDay) {
    if (s.tool == "clear") {
        p.save();
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(0, 0, doodle::kBoardWidth, doodle::kBoardHeight, Qt::transparent);
        p.restore();
        return;
    }
    if (s.p.size() < 2) return;

    p.save();
    bool isEraser = (s.tool == "eraser");
    p.setCompositionMode(isEraser ? QPainter::CompositionMode_DestinationOut
                                  : QPainter::CompositionMode_SourceOver);
    p.setOpacity(s.tool == "marker" ? 0.38 : 1.0);
    int ci = std::clamp(s.color, 0, 5);
    QColor col(isDay ? kDayPalette[ci] : kNightPalette[ci]);

    if (s.p.size() == 2) {
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        double r = static_cast<double>(s.width) / 2.0;
        p.drawEllipse(QPointF(s.p[0], s.p[1]), r, r);
    } else {
        QPen pen(col, static_cast<double>(s.width), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        QPainterPath path;
        path.moveTo(s.p[0], s.p[1]);
        for (size_t i = 2; i + 2 < s.p.size(); i += 2) {
            double mx = (static_cast<double>(s.p[i]) + static_cast<double>(s.p[i + 2])) * 0.5;
            double my = (static_cast<double>(s.p[i + 1]) + static_cast<double>(s.p[i + 3])) * 0.5;
            path.quadTo(s.p[i], s.p[i + 1], mx, my);
        }
        path.lineTo(s.p[s.p.size() - 2], s.p[s.p.size() - 1]);
        p.drawPath(path);
    }
    p.restore();
}

}  // namespace

DoodleBridge::DoodleBridge(Config cfg, QObject* parent) : QObject(parent), cfg_(std::move(cfg)) {
    ::umask(0077);
    std::error_code ec;
    fs::create_directories(cfg_.data_dir, ec);
    ::chmod(cfg_.data_dir.c_str(), 0700);

    lock_fd_ = ::open((cfg_.data_dir / "lock").c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (lock_fd_ >= 0) {
        ::flock(lock_fd_, LOCK_EX | LOCK_NB);
    }

    fs::path board_path = cfg_.data_dir / "board.json";
    if (cfg_.stage) {
        std::string tmpl = (cfg_.data_dir / "stage-XXXXXX").string();
        std::vector<char> buf(tmpl.begin(), tmpl.end());
        buf.push_back('\0');
        if (char* res = ::mkdtemp(buf.data())) {
            stage_dir_ = res;
            board_path = stage_dir_ / "board.json";
            if (cfg_.stage_from) {
                fs::copy_file(*cfg_.stage_from, board_path, fs::copy_options::overwrite_existing, ec);
            }
        }
    }

    board_ = std::make_unique<doodle::Board>(board_path);
    keyfile_ = cfg_.data_dir / "stage-session.json";
    if (cfg_.stage) {
        board_->agent_key = doodle::token_urlsafe(32);
        if (!cfg_.stage_from) {
            board_->doc.name = cfg_.agent ? "Untitled" : "Flight plan";
        }
    }

    doodle::HttpWsServer::Config scfg;
    scfg.bind_host = "127.0.0.1";
    scfg.port = cfg_.port;
    scfg.allowed_hosts.insert("127.0.0.1:" + std::to_string(cfg_.port));
    scfg.web_dir = cfg_.root_dir / "web";

    server_ = std::make_unique<doodle::HttpWsServer>(std::move(scfg));
    assistant_ = std::make_unique<doodle::Assistant>(
        *board_, *server_, cfg_.root_dir / "assets", cfg_.whisper_model, cfg_.agent);
    board_->assistant = assistant_.get();

    // Register in-process local host peer (peer_id = 1)
    board_->peer_connected(kLocalPeerId);
    board_->peers[kLocalPeerId].role = "host";

    board_->on_send = [this](uint64_t pid, std::string raw) {
        if (pid == kLocalPeerId) {
            handleLocalPeerMessage(raw);
        } else {
            server_->ws_send_text(pid, std::move(raw));
        }
    };
    board_->on_close = [this](uint64_t pid, uint16_t code, std::string reason) {
        if (pid != kLocalPeerId) {
            server_->ws_close(pid, code, std::move(reason));
        }
    };
    board_->on_dirty = [this]() { scheduleSaveOnServerThread(); };

    server_->on_ws_open = [this](uint64_t pid) {
        uint64_t remote_id = pid + 100;  // avoid colliding with kLocalPeerId = 1
        board_->peer_connected(remote_id);
    };
    server_->on_ws_message = [this](uint64_t pid, std::string_view raw) {
        board_->handle_raw_message(pid + 100, raw);
        syncSnapshotFromBoard();
    };
    server_->on_ws_close = [this](uint64_t pid) {
        board_->peer_disconnected(pid + 100);
        syncSnapshotFromBoard();
    };

    try {
        server_->start_listening();
        if (cfg_.stage && board_->agent_key) {
            doodle::Json kf = doodle::Json::object();
            kf.set("port", static_cast<int>(server_->bound_port()));
            kf.set("key", *board_->agent_key);
            doodle::atomic_save_file(keyfile_, kf.dump());
        }
    } catch (...) {
        // Port busy: still run native UI in local-only mode!
    }

    syncSnapshotFromBoard();

    server_thread_ = std::thread([this]() { server_->run(); });
}

DoodleBridge::~DoodleBridge() {
    if (assistant_) assistant_->shutdown();
    if (server_) server_->request_stop();
    if (server_thread_.joinable()) server_thread_.join();
    if (save_thread_.joinable()) save_thread_.join();
    std::error_code ec;
    if (cfg_.stage) {
        fs::remove(keyfile_, ec);
        if (!stage_dir_.empty()) fs::remove_all(stage_dir_, ec);
    } else if (board_) {
        doodle::atomic_save_file(board_->path, board_->doc.to_json_string());
    }
    if (lock_fd_ >= 0) ::close(lock_fd_);
}

void DoodleBridge::scheduleSaveOnServerThread() {
    if (!save_scheduled_ && !save_in_flight_) {
        save_scheduled_ = true;
        server_->add_timer(std::chrono::milliseconds(90), [this]() {
            if (!board_->dirty || save_in_flight_) return;
            save_scheduled_ = false;
            board_->dirty = false;
            save_in_flight_ = true;
            uint64_t rev = board_->serial;
            std::string snapshot = board_->doc.to_json_string();
            fs::path target = board_->path;
            if (save_thread_.joinable()) save_thread_.join();
            save_thread_ = std::thread([this, rev, target, snapshot = std::move(snapshot)]() {
                bool ok = doodle::atomic_save_file(target, snapshot);
                server_->post([this, rev, ok]() {
                    save_in_flight_ = false;
                    board_->failed = !ok;
                    if (ok) {
                        doodle::Json saved = doodle::Json::object();
                        saved.set("op", "saved");
                        saved.set("rev", static_cast<int64_t>(rev));
                        board_->broadcast(saved);
                    } else {
                        doodle::Json err = doodle::Json::object();
                        err.set("op", "error");
                        err.set("message", "Could not save. Export a copy now.");
                        board_->broadcast(err);
                        board_->dirty = true;
                        scheduleSaveOnServerThread();
                    }
                    syncSnapshotFromBoard();
                });
            });
        });
    }
}

void DoodleBridge::syncSnapshotFromBoard() {
    bool board_meta_changed = false;
    {
        std::lock_guard<std::mutex> lock(snap_mu_);
        snap_.paper = board_->doc.paper;
        snap_.committed.clear();
        size_t start_idx = board_->doc.index;
        while (start_idx > 0 && board_->doc.items[start_idx - 1].tool != "clear") {
            --start_idx;
        }
        snap_.committed.assign(board_->doc.items.begin() + static_cast<ptrdiff_t>(start_idx),
                               board_->doc.items.begin() + static_cast<ptrdiff_t>(board_->doc.index));
        snap_.live.clear();
        snap_.has_agent_tip = false;
        for (const auto& [_, st] : board_->active) {
            snap_.live.push_back(st);
            if (st.agent && st.p.size() >= 2) {
                snap_.has_agent_tip = true;
                snap_.agent_tip_pos = QPointF(st.p[st.p.size() - 2], st.p[st.p.size() - 1]);
                snap_.agent_tip_offline = st.offline;
            }
        }
        if (cached_image_uri_ != board_->doc.image) {
            cached_image_uri_ = board_->doc.image;
            snap_.bg_image = QImage();
            auto comma = cached_image_uri_.find(',');
            if (comma != std::string::npos) {
                QByteArray b64 = QByteArray::fromStdString(cached_image_uri_.substr(comma + 1));
                snap_.bg_image.loadFromData(QByteArray::fromBase64(b64));
            }
            board_meta_changed = true;
        }
        QString new_name = QString::fromStdString(board_->doc.name);
        QString new_paper = QString::fromStdString(board_->doc.paper);
        bool new_undo = board_->doc.index > 0;
        bool new_redo = board_->doc.index < board_->doc.items.size();
        bool new_ink = !snap_.committed.empty();
        int new_count = static_cast<int>(snap_.committed.size());
        if (new_name != cached_name_ || new_paper != cached_paper_ ||
            new_undo != cached_can_undo_ || new_redo != cached_can_redo_ ||
            new_ink != cached_has_ink_ || new_count != cached_stroke_count_) {
            cached_name_ = new_name;
            cached_paper_ = new_paper;
            cached_can_undo_ = new_undo;
            cached_can_redo_ = new_redo;
            cached_has_ink_ = new_ink;
            cached_stroke_count_ = new_count;
            board_meta_changed = true;
        }
        cached_save_failed_ = board_->failed;
        cached_rev_ = board_->serial;
    }

    QMetaObject::invokeMethod(
        this,
        [this, board_meta_changed]() {
            if (board_meta_changed) emit boardChanged();
            emit canvasDirty();
            emit statusChanged();
        },
        Qt::QueuedConnection);
}

void DoodleBridge::handleLocalPeerMessage(const std::string& raw) {
    try {
        doodle::Json m = doodle::Json::parse(raw);
        const std::string& op = m.at("op").as_string();
        if (op == "laser") {
            const auto& p = m.at("p").as_array();
            {
                std::lock_guard<std::mutex> lock(snap_mu_);
                snap_.has_laser = true;
                snap_.laser_pos = QPointF(static_cast<double>(p[0].as_int()),
                                          static_cast<double>(p[1].as_int()));
            }
            QMetaObject::invokeMethod(
                this,
                [this]() {
                    emit canvasDirty();
                    QTimer::singleShot(650, this, [this]() {
                        {
                            std::lock_guard<std::mutex> lock(snap_mu_);
                            snap_.has_laser = false;
                        }
                        emit canvasDirty();
                    });
                },
                Qt::QueuedConnection);
            return;
        }
        if (op == "error") {
            QString msg = QString::fromStdString(m.at("message").as_string());
            QMetaObject::invokeMethod(this, [this, msg]() { showNotice(msg); }, Qt::QueuedConnection);
            return;
        }
        if (op == "assistant") {
            std::string state = m.at("state").as_string();
            QMetaObject::invokeMethod(
                this,
                [this, state, m = std::move(m)]() {
                    if (state == "identity") {
                        QVariantList choices;
                        QVariantMap off;
                        off["id"] = "offline";
                        off["label"] = "On this device";
                        choices.append(off);
                        std::string backend = m.contains("backend") ? m.at("backend").as_string() : "";
                        if (m.contains("choices") && m.at("choices").is_object()) {
                            for (const auto& [k, v] : m.at("choices").as_object()) {
                                QVariantMap entry;
                                entry["id"] = QString::fromStdString(k);
                                QString label = QString::fromStdString(v.as_string());
                                if (k == backend) label += " · Default";
                                entry["label"] = label;
                                entry["isDefault"] = (k == backend);
                                choices.append(entry);
                            }
                        }
                        agentChoices_ = choices;
                        agentBackend_ = QString::fromStdString(backend.empty() ? "offline" : backend);
                        askStatus_ = m.contains("message")
                                         ? QString::fromStdString(m.at("message").as_string())
                                         : QString();
                        emit assistantChanged();
                        if (agentBackend_ != "offline") requestModels(agentBackend_);
                    } else if (state == "models") {
                        QVariantList models;
                        QVariantMap def;
                        def["id"] = "";
                        def["label"] = "Agent default";
                        models.append(def);
                        if (m.contains("models") && m.at("models").is_object()) {
                            for (const auto& [k, v] : m.at("models").as_object()) {
                                QVariantMap entry;
                                entry["id"] = QString::fromStdString(k);
                                entry["label"] = QString::fromStdString(v.as_string());
                                models.append(entry);
                            }
                        }
                        modelChoices_ = models;
                        modelNote_ = m.contains("message")
                                         ? QString::fromStdString(m.at("message").as_string())
                                         : QString();
                        emit assistantChanged();
                    } else if (state == "thinking") {
                        busy_ = true;
                        busyText_ = "Preparing drawing…";
                        emit assistantChanged();
                    } else if (state == "drawing") {
                        busy_ = true;
                        int64_t cnt = m.contains("count") ? m.at("count").as_int() : 0;
                        busyText_ = QString("Drawing · %1 strokes").arg(cnt);
                        emit assistantChanged();
                    } else if (state == "done" || state == "stopped") {
                        busy_ = false;
                        busyText_.clear();
                        emit assistantChanged();
                    } else if (state == "failure") {
                        busy_ = false;
                        busyText_.clear();
                        QString msg = m.contains("message")
                                          ? QString::fromStdString(m.at("message").as_string())
                                          : "Could not draw request.";
                        askStatus_ = msg;
                        showNotice(msg);
                        emit assistantChanged();
                    }
                },
                Qt::QueuedConnection);
            return;
        }
        syncSnapshotFromBoard();
    } catch (...) {}
}

DoodleBridge::RenderSnapshot DoodleBridge::renderSnapshot() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return snap_;
}

QString DoodleBridge::name() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_name_;
}
QString DoodleBridge::paper() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_paper_;
}
bool DoodleBridge::canUndo() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_can_undo_;
}
bool DoodleBridge::canRedo() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_can_redo_;
}
bool DoodleBridge::hasInk() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_has_ink_;
}
int DoodleBridge::strokeCount() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_stroke_count_;
}
bool DoodleBridge::saveFailed() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return cached_save_failed_;
}
bool DoodleBridge::hasBackgroundImage() const {
    std::lock_guard<std::mutex> lock(snap_mu_);
    return !snap_.bg_image.isNull();
}
QString DoodleBridge::statusText() const {
    return saveFailed() ? "Save failed" : "Local";
}

int DoodleBridge::toolSlot(const QString& t) const {
    if (t == "fine") return 0;
    if (t == "pen") return 1;
    if (t == "marker") return 2;
    if (t == "eraser") return 3;
    return 1;
}

int DoodleBridge::colorIndex() const {
    return tool_color_[toolSlot(tool_)];
}

int DoodleBridge::strokeWidth() const {
    int slot = toolSlot(tool_);
    return kToolWidths[slot][std::clamp(tool_size_idx_[slot], 0, 2)];
}

QVariantList DoodleBridge::paletteColors() const {
    bool isDay = (paper() == "day");
    QVariantList out;
    for (int i = 0; i < 6; ++i) {
        out.append(QString(isDay ? kDayPalette[i] : kNightPalette[i]));
    }
    return out;
}

QVariantList DoodleBridge::widthOptions() const {
    int slot = toolSlot(tool_);
    QVariantList out;
    for (int i = 0; i < 3; ++i) out.append(kToolWidths[slot][i]);
    return out;
}

void DoodleBridge::setTool(const QString& newTool) {
    if (tool_ == newTool) return;
    tool_ = newTool;
    emit toolChanged();
}

void DoodleBridge::setColorIndex(int idx) {
    if (idx < 0 || idx >= 6) return;
    if (tool_ == "laser" || tool_ == "eraser") tool_ = "pen";
    tool_color_[toolSlot(tool_)] = idx;
    emit toolChanged();
}

void DoodleBridge::setStrokeWidthIndex(int idx) {
    if (idx < 0 || idx >= 3) return;
    tool_size_idx_[toolSlot(tool_)] = idx;
    emit toolChanged();
}

void DoodleBridge::setZoom(double z) {
    z = std::clamp(z, 1.0, 5.0);
    if (std::abs(z - zoom_) < 0.001) return;
    zoom_ = z;
    emit viewChanged();
}

void DoodleBridge::togglePresent() {
    presenting_ = !presenting_;
    zoom_ = 1.0;
    emit viewChanged();
    if (presenting_) showNotice("Press Esc to leave presentation");
}

void DoodleBridge::showNotice(const QString& msg) {
    noticeText_ = msg;
    emit noticeChanged();
    QTimer::singleShot(3000, this, [this, msg]() {
        if (noticeText_ == msg) {
            noticeText_.clear();
            emit noticeChanged();
        }
    });
}

void DoodleBridge::undo() {
    server_->post([this]() {
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "undo");
        board_->command(kLocalPeerId, cmd);
        syncSnapshotFromBoard();
    });
}

void DoodleBridge::redo() {
    server_->post([this]() {
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "redo");
        board_->command(kLocalPeerId, cmd);
        syncSnapshotFromBoard();
    });
}

void DoodleBridge::clearInk() {
    server_->post([this]() {
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "clear");
        board_->command(kLocalPeerId, cmd);
        syncSnapshotFromBoard();
    });
}

void DoodleBridge::togglePaper() {
    std::string next = (paper() == "night") ? "day" : "night";
    server_->post([this, next]() {
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "paper");
        cmd.set("value", next);
        board_->command(kLocalPeerId, cmd);
        syncSnapshotFromBoard();
    });
}

void DoodleBridge::setName(const QString& newName) {
    QString trimmed = newName.trimmed();
    if (trimmed.isEmpty()) trimmed = "Untitled";
    std::string val = trimmed.left(40).toStdString();
    server_->post([this, val]() {
        try {
            doodle::Json cmd = doodle::Json::object();
            cmd.set("op", "name");
            cmd.set("value", val);
            board_->command(kLocalPeerId, cmd);
            syncSnapshotFromBoard();
        } catch (...) {}
    });
}

void DoodleBridge::removeBackgroundImage() {
    server_->post([this]() {
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "image");
        cmd.set("value", "");
        board_->command(kLocalPeerId, cmd);
        syncSnapshotFromBoard();
    });
}

void DoodleBridge::identifyAgents() {
    server_->post([this]() {
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "identify");
        board_->command(kLocalPeerId, cmd);
    });
}

void DoodleBridge::requestModels(const QString& backend) {
    std::string b = backend.toStdString();
    server_->post([this, b]() {
        if (!cfg_.agent) return;
        doodle::Json cmd = doodle::Json::object();
        cmd.set("op", "models");
        cmd.set("backend", b);
        try {
            board_->command(kLocalPeerId, cmd);
        } catch (...) {}
    });
}

void DoodleBridge::submitAsk(const QString& backend,
                             bool pinned,
                             const QString& model,
                             const QString& text,
                             int seconds,
                             const QString& mode) {
    QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) return;
    if (backend == "offline") {
        QString low = trimmed.toLower();
        if (low == "undo" || low == "undo the last stroke") { undo(); return; }
        if (low == "redo" || low == "redo the last stroke") { redo(); return; }
    }

    std::string b = backend.toStdString();
    std::string m = (backend == "offline") ? "" : model.toStdString();
    std::string t = trimmed.toStdString();
    std::string md = hasInk() ? mode.toStdString() : "new";

    std::optional<std::string> thumb;
    if (md == "add" && backend != "offline") {
        if (backend == "codex") {
            QImage img = renderExportImage().scaled(800, 500, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            QByteArray bytes;
            QBuffer buf(&bytes);
            buf.open(QIODevice::WriteOnly);
            img.save(&buf, "PNG");
            thumb = bytes.toBase64().toStdString();
        } else {
            // Coarse 100x63 occupancy map matching web/ask.js
            QImage ink_only(doodle::kBoardWidth, doodle::kBoardHeight, QImage::Format_ARGB32_Premultiplied);
            ink_only.fill(Qt::transparent);
            auto snap = renderSnapshot();
            QPainter gp(&ink_only);
            gp.setRenderHint(QPainter::Antialiasing, true);
            for (const auto& s : snap.committed) paintStrokeOnPainter(gp, s, snap.paper == "day");
            gp.end();
            std::string grid;
            grid.reserve(63 * 101);
            for (int r = 0; r < 63; ++r) {
                if (r > 0) grid.push_back('\n');
                for (int c = 0; c < 100; ++c) {
                    bool hit = false;
                    int y0 = r * 16, y1 = std::min(doodle::kBoardHeight, y0 + 16);
                    int x0 = c * 16, x1 = std::min(doodle::kBoardWidth, x0 + 16);
                    for (int y = y0; y < y1 && !hit; ++y) {
                        const QRgb* line = reinterpret_cast<const QRgb*>(ink_only.constScanLine(y));
                        for (int x = x0; x < x1; ++x) {
                            if (qAlpha(line[x]) > 0) { hit = true; break; }
                        }
                    }
                    grid.push_back(hit ? '#' : '.');
                }
            }
            thumb = std::move(grid);
        }
    }

    uint64_t rev = 0;
    {
        std::lock_guard<std::mutex> lock(snap_mu_);
        rev = cached_rev_;
    }

    server_->post([this, b, pinned, m, t, seconds, md, rev, thumb = std::move(thumb)]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "ask");
        req.set("backend", b);
        req.set("pinned", pinned);
        req.set("model", m);
        req.set("text", t);
        req.set("seconds", seconds);
        req.set("mode", md);
        req.set("rev", static_cast<int64_t>(rev));
        if (thumb) req.set("thumbnail", *thumb);
        try {
            board_->command(kLocalPeerId, req);
        } catch (...) {}
    });
}

void DoodleBridge::interruptAsk() {
    server_->post([this]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "interrupt");
        try {
            board_->command(kLocalPeerId, req);
        } catch (...) {}
    });
}

void DoodleBridge::localStartStroke(int x, int y) {
    if (tool_ == "laser") {
        localLaser(x, y);
        return;
    }
    x = std::clamp(x, 0, doodle::kBoardWidth);
    y = std::clamp(y, 0, doodle::kBoardHeight);
    local_stroke_id_ = doodle::token_hex(12);
    local_sent_ = 2;
    std::string sid = local_stroke_id_;
    std::string t = tool_.toStdString();
    int col = colorIndex();
    int wid = strokeWidth();
    server_->post([this, sid, t, col, wid, x, y]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "start");
        req.set("id", sid);
        req.set("tool", t);
        req.set("color", col);
        req.set("width", wid);
        doodle::Json p = doodle::Json::array();
        p.push_back(x);
        p.push_back(y);
        req.set("p", std::move(p));
        try {
            board_->command(kLocalPeerId, req);
            syncSnapshotFromBoard();
        } catch (...) {}
    });
}

void DoodleBridge::localMoveStroke(int x, int y) {
    if (tool_ == "laser") {
        localLaser(x, y);
        return;
    }
    if (local_stroke_id_.empty()) return;
    x = std::clamp(x, 0, doodle::kBoardWidth);
    y = std::clamp(y, 0, doodle::kBoardHeight);
    std::string sid = local_stroke_id_;
    size_t at = local_sent_;
    local_sent_ += 2;
    server_->post([this, sid, at, x, y]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "move");
        req.set("id", sid);
        req.set("at", static_cast<int64_t>(at));
        doodle::Json p = doodle::Json::array();
        p.push_back(x);
        p.push_back(y);
        req.set("p", std::move(p));
        try {
            board_->command(kLocalPeerId, req);
            syncSnapshotFromBoard();
        } catch (...) {}
    });
}

void DoodleBridge::localEndStroke() {
    if (local_stroke_id_.empty()) return;
    std::string sid = std::move(local_stroke_id_);
    size_t at = local_sent_;
    local_sent_ = 0;
    server_->post([this, sid, at]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "end");
        req.set("id", sid);
        req.set("at", static_cast<int64_t>(at));
        try {
            board_->command(kLocalPeerId, req);
            syncSnapshotFromBoard();
        } catch (...) {}
    });
}

void DoodleBridge::localCancelStroke() {
    if (local_stroke_id_.empty()) return;
    std::string sid = std::move(local_stroke_id_);
    size_t at = local_sent_;
    local_sent_ = 0;
    server_->post([this, sid, at]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "cancel");
        req.set("id", sid);
        req.set("at", static_cast<int64_t>(at));
        try {
            board_->command(kLocalPeerId, req);
            syncSnapshotFromBoard();
        } catch (...) {}
    });
}

void DoodleBridge::localLaser(int x, int y) {
    x = std::clamp(x, 0, doodle::kBoardWidth);
    y = std::clamp(y, 0, doodle::kBoardHeight);
    server_->post([this, x, y]() {
        doodle::Json req = doodle::Json::object();
        req.set("op", "laser");
        doodle::Json p = doodle::Json::array();
        p.push_back(x);
        p.push_back(y);
        req.set("p", std::move(p));
        try {
            board_->command(kLocalPeerId, req);
        } catch (...) {}
    });
}

QImage DoodleBridge::renderExportImage() const {
    auto snap = renderSnapshot();
    bool isDay = (snap.paper == "day");
    QImage out(doodle::kBoardWidth, doodle::kBoardHeight, QImage::Format_ARGB32_Premultiplied);
    out.fill(QColor(isDay ? "#f8f6f1" : "#14161f"));

    QPainter g(&out);
    g.setRenderHint(QPainter::Antialiasing, true);
    if (!snap.bg_image.isNull()) {
        double f = std::min(static_cast<double>(doodle::kBoardWidth) / snap.bg_image.width(),
                            static_cast<double>(doodle::kBoardHeight) / snap.bg_image.height());
        double w = snap.bg_image.width() * f;
        double h = snap.bg_image.height() * f;
        g.drawImage(QRectF((doodle::kBoardWidth - w) * 0.5, (doodle::kBoardHeight - h) * 0.5, w, h),
                    snap.bg_image);
    }

    QImage ink(doodle::kBoardWidth, doodle::kBoardHeight, QImage::Format_ARGB32_Premultiplied);
    ink.fill(Qt::transparent);
    QPainter ip(&ink);
    ip.setRenderHint(QPainter::Antialiasing, true);
    for (const auto& s : snap.committed) paintStrokeOnPainter(ip, s, isDay);
    ip.end();
    g.drawImage(0, 0, ink);
    g.end();
    return out;
}

QString DoodleBridge::buildSvgExport() const {
    auto snap = renderSnapshot();
    bool isDay = (snap.paper == "day");
    QString paperCol = isDay ? "#f8f6f1" : "#14161f";
    QString rect = "<rect width=\"1600\" height=\"1000\" fill=\"";
    QString svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1600\" height=\"1000\" viewBox=\"0 0 1600 1000\">" +
                  rect + paperCol + "\"/>";
    QString stack, defs;
    int mask = 0;
    for (const auto& s : snap.committed) {
        if (s.tool == "clear" || s.p.size() < 2) continue;
        bool erase = (s.tool == "eraser");
        int ci = std::clamp(s.color, 0, 5);
        QString color = erase ? "black" : QString(isDay ? kDayPalette[ci] : kNightPalette[ci]);
        QString opacity = (s.tool == "marker") ? " opacity=\"0.38\"" : "";
        QString shape;
        if (s.p.size() == 2) {
            shape = QString("<circle cx=\"%1\" cy=\"%2\" r=\"%3\" fill=\"%4\"%5/>")
                        .arg(s.p[0]).arg(s.p[1]).arg(static_cast<double>(s.width) / 2.0)
                        .arg(color).arg(opacity);
        } else {
            QString d = QString("M%1 %2").arg(s.p[0]).arg(s.p[1]);
            for (size_t i = 2; i + 2 < s.p.size(); i += 2) {
                double mx = (static_cast<double>(s.p[i]) + static_cast<double>(s.p[i + 2])) * 0.5;
                double my = (static_cast<double>(s.p[i + 1]) + static_cast<double>(s.p[i + 3])) * 0.5;
                d += QString("Q%1 %2 %3 %4").arg(s.p[i]).arg(s.p[i + 1]).arg(mx).arg(my);
            }
            d += QString("L%1 %2").arg(s.p[s.p.size() - 2]).arg(s.p[s.p.size() - 1]);
            shape = QString("<path d=\"%1\" fill=\"none\" stroke=\"%2\" stroke-width=\"%3\" stroke-linecap=\"round\" stroke-linejoin=\"round\"%4/>")
                        .arg(d).arg(color).arg(s.width).arg(opacity);
        }
        if (erase) {
            ++mask;
            defs += QString("<mask id=\"m%1\" maskUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" width=\"1600\" height=\"1000\">%2white\"/>%3</mask>")
                        .arg(mask).arg(rect).arg(shape);
            stack = QString("<g mask=\"url(#m%1)\">%2</g>").arg(mask).arg(stack);
        } else {
            stack += shape;
        }
    }
    return svg + "<defs>" + defs + "</defs>" + stack + "</svg>";
}

QString DoodleBridge::exportPng(const QString& path) {
    QString outPath = path;
    if (outPath.isEmpty()) {
        QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        if (dir.isEmpty()) dir = QDir::homePath();
        QDir().mkpath(dir);
        QString safe = name();
        for (QChar& c : safe) {
            if (!c.isLetterOrNumber() && c != '_' && c != '-') c = '_';
        }
        outPath = dir + "/" + safe + "-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
    }
    if (renderExportImage().save(outPath, "PNG")) {
        showNotice("Exported " + outPath);
        return outPath;
    }
    showNotice("PNG export failed");
    return {};
}

QString DoodleBridge::exportSvg(const QString& path) {
    QString outPath = path;
    if (outPath.isEmpty()) {
        QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        if (dir.isEmpty()) dir = QDir::homePath();
        QDir().mkpath(dir);
        QString safe = name();
        for (QChar& c : safe) {
            if (!c.isLetterOrNumber() && c != '_' && c != '-') c = '_';
        }
        outPath = dir + "/" + safe + "-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".svg";
    }
    std::ofstream out(outPath.toStdString(), std::ios::binary);
    if (out) {
        std::string svg = buildSvgExport().toStdString();
        out.write(svg.data(), static_cast<std::streamsize>(svg.size()));
        showNotice("Exported " + outPath);
        return outPath;
    }
    showNotice("SVG export failed");
    return {};
}

}  // namespace doodle::ui
