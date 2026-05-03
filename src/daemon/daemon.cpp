#include <QApplication>
#include <QTimer>
#include <QClipboard>
#include <QMimeData>
#include <QProcess>
#include <QDBusConnection>
#include <QDBusAbstractAdaptor>
#include <QStandardPaths>
#include <QDir>
#include <QTextStream>
#include <iostream>
#include "../common/clipboarddb.hpp"

class DaemonAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.powercli.Clipboard")

public:
    explicit DaemonAdaptor(ClipboardDB& db, QObject* parent) : QDBusAbstractAdaptor(parent), m_db(db) {}

public Q_SLOTS:
    QString getRecent(int limit) {
        auto entries = m_db.recent(limit);
        QString result;
        QTextStream out(&result);
        out << "[";
        bool first = true;
        for (const auto& e : entries) {
            if (!first) out << ",";
            first = false;
            out << "{\"id\":" << e.id
                << ",\"text\":\"" << QString::fromStdString(e.text).replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", "\\n").replace("\r", "\\r") << "\""
                << ",\"timestamp\":" << e.timestamp
                << ",\"copy_count\":" << e.copy_count
                << "}";
        }
        out << "]";
        return result;
    }

    QString getEntry(int id) {
        auto entry = m_db.get(id);
        if (!entry) return "";
        return QString::fromStdString(entry->text);
    }

    void incrementCopyCount(int id) {
        m_db.increment_copy_count(id);
    }

    QString search(const QString& query) {
        auto entries = m_db.search(query.toStdString());
        QString result;
        QTextStream out(&result);
        out << "[";
        bool first = true;
        for (const auto& e : entries) {
            if (!first) out << ",";
            first = false;
            out << "{\"id\":" << e.id
                << ",\"text\":\"" << QString::fromStdString(e.text).replace("\\", "\\\\").replace("\"", "\\\"").replace("\n", "\\n").replace("\r", "\\r") << "\""
                << ",\"timestamp\":" << e.timestamp
                << ",\"copy_count\":" << e.copy_count
                << "}";
        }
        out << "]";
        return result;
    }

    Q_NOREPLY void clear() {
        m_db.clear();
    }

private:
    ClipboardDB& m_db;
};

class ClipboardPoller : public QObject {
    Q_OBJECT
public:
    explicit ClipboardPoller(QObject* parent = nullptr) : QObject(parent) {
        // Try Qt clipboard first
        connect(QApplication::clipboard(), &QClipboard::dataChanged, this, &ClipboardPoller::onQtClipboardChanged);

        // Also poll wl-paste as fallback for Wayland
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, &ClipboardPoller::pollWlPaste);
        m_timer->start(500);
    }

    void start() {
        std::cout << "Monitoring clipboard (Qt + wl-paste polling)" << std::endl;
    }

private Q_SLOTS:
    void onQtClipboardChanged() {
        QString text = QApplication::clipboard()->text();
        if (!text.isEmpty() && text != m_last) {
            m_last = text;
            emit textCaptured(text);
        }
    }

    void pollWlPaste() {
        // Only poll if we haven't gotten a Qt event recently
        if (m_process && m_process->state() != QProcess::NotRunning) return;

        m_process = new QProcess(this);
        m_process->setProcessChannelMode(QProcess::SeparateChannels);
        m_process->start("wl-paste", {"--no-newline", "--type", "text/plain"});

        QObject::connect(m_process, &QProcess::finished, this, [this](int exitCode) {
            if (exitCode == 0) {
                QString text = QString::fromUtf8(m_process->readAllStandardOutput());
                if (!text.isEmpty() && text != m_last) {
                    m_last = text;
                    emit textCaptured(text);
                }
            }
            m_process->deleteLater();
            m_process = nullptr;
        });

        QObject::connect(m_process, QOverload<QProcess::ProcessError>::of(&QProcess::errorOccurred),
            this, [this]() {
                m_process->deleteLater();
                m_process = nullptr;
            });
    }

signals:
    void textCaptured(const QString& text);

private:
    QTimer* m_timer;
    QProcess* m_process = nullptr;
    QString m_last;
};

class DaemonObject : public QObject {
    Q_OBJECT
public:
    explicit DaemonObject(ClipboardDB& db, QObject* parent = nullptr)
        : QObject(parent), m_db(db), m_adaptor(new DaemonAdaptor(db, this)), m_poller(new ClipboardPoller(this)) {
        QDBusConnection::sessionBus().registerObject("/clipboard", this,
            QDBusConnection::ExportAdaptors | QDBusConnection::ExportAllSlots);

        connect(m_poller, &ClipboardPoller::textCaptured, this, [this](const QString& text) {
            std::cout << "Captured: " << text.left(50).toStdString() << std::endl;
            m_db.insert(text.toStdString());
        });
    }

    void start() {
        m_poller->start();
    }

private:
    ClipboardDB& m_db;
    DaemonAdaptor* m_adaptor;
    ClipboardPoller* m_poller;
};

#include "daemon.moc"

void runDaemon(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-daemon");
    app.setOrganizationName("powercli");

    QString dbPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dbPath);
    dbPath += "/clipboard.db";

    auto db = std::make_unique<ClipboardDB>(dbPath.toStdString());
    db->init();

    auto daemonObj = new DaemonObject(*db, &app);
    daemonObj->start();

    QDBusConnection sessionBus = QDBusConnection::sessionBus();
    if (!sessionBus.registerService("org.powercli")) {
        std::cerr << "Failed to register D-Bus service" << std::endl;
        return;
    }

    std::cout << "power-daemon running on org.powercli/clipboard" << std::endl;
    app.exec();
}
