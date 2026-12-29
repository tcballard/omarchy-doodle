#pragma once

#include "assistant.hpp"
#include "board.hpp"
#include "http_ws.hpp"

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPointF>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace doodle::ui {

class DoodleBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY boardChanged)
    Q_PROPERTY(QString paper READ paper NOTIFY boardChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY boardChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY boardChanged)
    Q_PROPERTY(bool hasInk READ hasInk NOTIFY boardChanged)
    Q_PROPERTY(int strokeCount READ strokeCount NOTIFY boardChanged)
    Q_PROPERTY(QString tool READ tool NOTIFY toolChanged)
    Q_PROPERTY(int colorIndex READ colorIndex NOTIFY toolChanged)
    Q_PROPERTY(int strokeWidth READ strokeWidth NOTIFY toolChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY viewChanged)
    Q_PROPERTY(bool presenting READ presenting NOTIFY viewChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(bool saveFailed READ saveFailed NOTIFY statusChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY assistantChanged)
    Q_PROPERTY(QString busyText READ busyText NOTIFY assistantChanged)
    Q_PROPERTY(bool agentsEnabled READ agentsEnabled CONSTANT)
    Q_PROPERTY(QString agentBackend READ agentBackend NOTIFY assistantChanged)
    Q_PROPERTY(QVariantList agentChoices READ agentChoices NOTIFY assistantChanged)
    Q_PROPERTY(QVariantList modelChoices READ modelChoices NOTIFY assistantChanged)
    Q_PROPERTY(QString modelNote READ modelNote NOTIFY assistantChanged)
    Q_PROPERTY(QString askStatus READ askStatus NOTIFY assistantChanged)
    Q_PROPERTY(QString noticeText READ noticeText NOTIFY noticeChanged)
    Q_PROPERTY(bool hasBackgroundImage READ hasBackgroundImage NOTIFY boardChanged)
    Q_PROPERTY(QVariantList paletteColors READ paletteColors NOTIFY boardChanged)
    Q_PROPERTY(QVariantList widthOptions READ widthOptions NOTIFY toolChanged)

public:
    struct Config {
        std::filesystem::path root_dir;
        std::filesystem::path data_dir;
        uint16_t port = 8772;
        bool stage = false;
        std::optional<std::filesystem::path> stage_from;
        bool agent = false;
        std::optional<std::filesystem::path> whisper_model;
    };

    explicit DoodleBridge(Config cfg, QObject* parent = nullptr);
    ~DoodleBridge() override;

    // Thread-safe snapshot for BoardCanvas painting
    struct RenderSnapshot {
        std::string paper;
        std::vector<doodle::Stroke> committed;
        std::vector<doodle::Stroke> live;
        QImage bg_image;
        bool has_laser = false;
        QPointF laser_pos;
        bool has_agent_tip = false;
        QPointF agent_tip_pos;
        bool agent_tip_offline = false;
    };
    RenderSnapshot renderSnapshot() const;

    QString name() const;
    QString paper() const;
    bool canUndo() const;
    bool canRedo() const;
    bool hasInk() const;
    int strokeCount() const;
    QString tool() const { return tool_; }
    int colorIndex() const;
    int strokeWidth() const;
    double zoom() const { return zoom_; }
    bool presenting() const { return presenting_; }
    QString statusText() const;
    bool saveFailed() const;
    bool busy() const { return busy_; }
    QString busyText() const { return busyText_; }
    bool agentsEnabled() const { return cfg_.agent; }
    QString agentBackend() const { return agentBackend_; }
    QVariantList agentChoices() const { return agentChoices_; }
    QVariantList modelChoices() const { return modelChoices_; }
    QString modelNote() const { return modelNote_; }
    QString askStatus() const { return askStatus_; }
    QString noticeText() const { return noticeText_; }
    bool hasBackgroundImage() const;
    QVariantList paletteColors() const;
    QVariantList widthOptions() const;

    // User actions from QML
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void clearInk();
    Q_INVOKABLE void togglePaper();
    Q_INVOKABLE void setName(const QString& newName);
    Q_INVOKABLE void setTool(const QString& newTool);
    Q_INVOKABLE void setColorIndex(int idx);
    Q_INVOKABLE void setStrokeWidthIndex(int idx);
    Q_INVOKABLE void setZoom(double z);
    Q_INVOKABLE void togglePresent();
    Q_INVOKABLE void showNotice(const QString& msg);

    // Export (native PNG & SVG)
    Q_INVOKABLE QString exportPng(const QString& path = QString());
    Q_INVOKABLE QString exportSvg(const QString& path = QString());
    Q_INVOKABLE void removeBackgroundImage();

    // Offline & streaming agent drawing
    Q_INVOKABLE void identifyAgents();
    Q_INVOKABLE void requestModels(const QString& backend);
    Q_INVOKABLE void submitAsk(const QString& backend,
                               bool pinned,
                               const QString& model,
                               const QString& text,
                               int seconds,
                               const QString& mode);
    Q_INVOKABLE void interruptAsk();

    // Direct local canvas drawing (zero WebSocket hop!)
    void localStartStroke(int x, int y);
    void localMoveStroke(int x, int y);
    void localEndStroke();
    void localCancelStroke();
    void localLaser(int x, int y);

signals:
    void boardChanged();
    void canvasDirty();
    void toolChanged();
    void viewChanged();
    void statusChanged();
    void assistantChanged();
    void noticeChanged();

private:
    static constexpr uint64_t kLocalPeerId = 1;

    Config cfg_;
    int lock_fd_ = -1;
    std::filesystem::path stage_dir_;
    std::filesystem::path keyfile_;

    std::unique_ptr<doodle::Board> board_;
    std::unique_ptr<doodle::HttpWsServer> server_;
    std::unique_ptr<doodle::Assistant> assistant_;
    std::thread server_thread_;

    mutable std::mutex snap_mu_;
    RenderSnapshot snap_;
    QString cached_name_ = "Untitled";
    QString cached_paper_ = "night";
    bool cached_can_undo_ = false;
    bool cached_can_redo_ = false;
    bool cached_has_ink_ = false;
    int cached_stroke_count_ = 0;
    bool cached_save_failed_ = false;
    uint64_t cached_rev_ = 0;
    std::string cached_image_uri_;

    // Tool settings matching web/ink.js
    QString tool_ = "pen";
    int tool_color_[4] = {0, 1, 4, 0};  // fine, pen, marker, eraser
    int tool_size_idx_[4] = {1, 1, 1, 1};
    double zoom_ = 1.0;
    bool presenting_ = false;

    // Local active stroke tracking (GUI thread)
    std::string local_stroke_id_;
    size_t local_sent_ = 0;

    // Assistant UI state
    bool busy_ = false;
    QString busyText_;
    QString agentBackend_ = "offline";
    QVariantList agentChoices_;
    QVariantList modelChoices_;
    QString modelNote_;
    QString askStatus_;
    QString noticeText_;

    // Persistence state on server thread
    bool save_scheduled_ = false;
    bool save_in_flight_ = false;
    std::thread save_thread_;

    void syncSnapshotFromBoard();
    void handleLocalPeerMessage(const std::string& raw);
    void scheduleSaveOnServerThread();
    int toolSlot(const QString& t) const;
    QString buildSvgExport() const;
    QImage renderExportImage() const;
};

}  // namespace doodle::ui
