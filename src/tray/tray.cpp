#include <QApplication>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QClipboard>
#include <QDBusInterface>
#include <QDBusReply>
#include <QIcon>
#include <QProcess>
#include <QAction>
#include <QTimer>
#include <QLabel>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include "../common/clipboarddb.hpp"
#include <iostream>

static QString dbusCallResult(const QDBusMessage& reply) {
    if (reply.type() == QDBusMessage::ErrorMessage) {
        std::cerr << "D-Bus error: " << reply.errorMessage().toStdString() << std::endl;
        return QString();
    }
    if (!reply.arguments().isEmpty()) {
        return reply.arguments().constFirst().toString();
    }
    return QString();
}

static bool dbusCallSuccess(const QDBusMessage& reply) {
    return reply.type() != QDBusMessage::ErrorMessage && !reply.arguments().isEmpty();
}

class ClipboardHistoryWindow : public QWidget {
    Q_OBJECT
public:
    explicit ClipboardHistoryWindow(QWidget* parent = nullptr) : QWidget(parent) {
        setWindowTitle("Clipboard History");
        setMinimumSize(500, 400);

        auto layout = new QVBoxLayout(this);

        m_search = new QLineEdit(this);
        m_search->setPlaceholderText("Search clipboard history...");
        connect(m_search, &QLineEdit::textChanged, this, [this]() {
            if (m_search->text().isEmpty()) {
                loadRecent();
            } else {
                doSearch(m_search->text());
            }
        });
        layout->addWidget(m_search);

        m_list = new QListWidget(this);
        m_list->setAlternatingRowColors(true);
        connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
            int id = item->data(Qt::UserRole).toInt();
            onItemClicked(id);
        });
        layout->addWidget(m_list);

        auto btnLayout = new QHBoxLayout();
        auto clearBtn = new QPushButton("Clear History", this);
        connect(clearBtn, &QPushButton::clicked, this, [this]() {
            m_dbus->call("clear");
            m_list->clear();
        });
        btnLayout->addWidget(clearBtn);
        btnLayout->addStretch();
        layout->addLayout(btnLayout);

        loadRecent();
    }

private Q_SLOTS:
    void loadRecent() {
        auto reply = m_dbus->call("getRecent", 50);
        auto result = dbusCallResult(reply);
        if (!result.isEmpty()) {
            populate(result);
        }
    }

    void doSearch(const QString& query) {
        auto reply = m_dbus->call("search", query);
        auto result = dbusCallResult(reply);
        if (!result.isEmpty()) {
            populate(result);
        }
    }

    void onItemClicked(int id) {
        auto reply = m_dbus->call("getEntry", id);
        if (dbusCallSuccess(reply)) {
            QApplication::clipboard()->setText(dbusCallResult(reply));
            m_dbus->call("incrementCopyCount", id);
        }
    }

private:
    void populate(const QString& jsonStr) {
        m_list->clear();
        auto doc = QJsonDocument::fromJson(jsonStr.toUtf8());
        if (!doc.isArray()) return;

        for (const auto& val : doc.array()) {
            auto obj = val.toObject();
            auto text = obj["text"].toString();
            int entryId = obj["id"].toInt();
            auto copies = obj["copy_count"].toInt();

            QString display = text;
            if (display.length() > 80) display = display.left(80) + "...";
            if (copies > 0) display = QString("[%1x] %2").arg(copies + 1).arg(display);

            auto item = new QListWidgetItem(display);
            item->setData(Qt::UserRole, entryId);
            m_list->addItem(item);
        }
    }

    QDBusInterface* m_dbus = new QDBusInterface("org.powercli", "/clipboard", "org.powercli.Clipboard",
                                                  QDBusConnection::sessionBus(), this);
    QLineEdit* m_search;
    QListWidget* m_list;
};

class TrayApp : public QObject {
    Q_OBJECT
public:
    explicit TrayApp(QObject* parent = nullptr) : QObject(parent) {
        m_historyWindow = new ClipboardHistoryWindow();

        m_tray = new QSystemTrayIcon(QIcon::fromTheme("edit-paste", QIcon::fromTheme("utilities-clipboard")), this);

        auto menu = new QMenu();

        auto showHistory = menu->addAction("Show History");
        connect(showHistory, &QAction::triggered, this, [this]() {
            m_historyWindow->show();
            m_historyWindow->raise();
            m_historyWindow->activateWindow();
        });

        menu->addSeparator();

        auto recentMenu = menu->addMenu("Recent Clips");
        m_recentMenu = recentMenu;
        loadRecentMenu();

        menu->addSeparator();

        auto ocrAction = menu->addAction("OCR (Image to Text)");
        connect(ocrAction, &QAction::triggered, this, []() {
            QProcess::startDetached("power", {"ocr"});
        });

        auto pickerAction = menu->addAction("Color Picker");
        connect(pickerAction, &QAction::triggered, this, []() {
            QProcess::startDetached("power", {"picker"});
        });

        auto finderAction = menu->addAction("Find Cursor");
        connect(finderAction, &QAction::triggered, this, []() {
            QProcess::startDetached("power", {"cursor-finder"});
        });

        menu->addSeparator();

        auto quitAction = menu->addAction("Quit");
        connect(quitAction, &QAction::triggered, &QApplication::quit);

        m_tray->setContextMenu(menu);

        if (m_tray->isSystemTrayAvailable()) {
            m_tray->show();
            connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger) {
                    m_historyWindow->show();
                    m_historyWindow->raise();
                    m_historyWindow->activateWindow();
                }
            });
        } else {
            m_historyWindow->show();
            std::cerr << "System tray not available, showing history window instead" << std::endl;
        }

        m_refreshTimer = new QTimer(this);
        connect(m_refreshTimer, &QTimer::timeout, this, &TrayApp::loadRecentMenu);
        m_refreshTimer->start(10000);
    }

private Q_SLOTS:
    void loadRecentMenu() {
        if (!m_recentMenu) return;
        m_recentMenu->clear();

        QDBusInterface dbus("org.powercli", "/clipboard", "org.powercli.Clipboard",
                            QDBusConnection::sessionBus());
        auto reply = dbus.call("getRecent", 10);
        auto result = dbusCallResult(reply);
        if (result.isEmpty()) return;

        auto doc = QJsonDocument::fromJson(result.toUtf8());
        if (!doc.isArray()) return;

        for (const auto& val : doc.array()) {
            auto obj = val.toObject();
            auto text = obj["text"].toString();
            int entryId = obj["id"].toInt();

            QString display = text;
            if (display.length() > 40) display = display.left(40) + "...";

            auto action = m_recentMenu->addAction(display);
            connect(action, &QAction::triggered, this, [this, entryId]() {
                QDBusInterface dbus("org.powercli", "/clipboard", "org.powercli.Clipboard",
                                    QDBusConnection::sessionBus());
                auto reply = dbus.call("getEntry", entryId);
                if (dbusCallSuccess(reply)) {
                    QApplication::clipboard()->setText(dbusCallResult(reply));
                    dbus.call("incrementCopyCount", entryId);
                    m_tray->showMessage("Copied", "Text copied to clipboard", QSystemTrayIcon::Information, 2000);
                }
            });
        }
    }

private:
    QSystemTrayIcon* m_tray;
    QMenu* m_recentMenu = nullptr;
    ClipboardHistoryWindow* m_historyWindow;
    QTimer* m_refreshTimer;
};

#include "tray.moc"

void runTray(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-tray");
    app.setQuitOnLastWindowClosed(false);

    TrayApp tray;

    app.exec();
}
