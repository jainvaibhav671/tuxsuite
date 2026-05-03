#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QClipboard>
#include <QPushButton>
#include <QTimer>
#include "../common/screenshot.hpp"

class PickerWindow : public QWidget {
    Q_OBJECT
public:
    explicit PickerWindow(const QString& hex, QWidget* parent = nullptr) : QWidget(parent), m_currentHex(hex) {
        setWindowTitle("TuxSuite - Color Picker");
        setMinimumSize(350, 150);

        auto layout = new QVBoxLayout(this);

        m_status = new QLabel("Picked " + hex, this);
        m_status->setAlignment(Qt::AlignCenter);
        layout->addWidget(m_status);

        m_resultLabel = new QLabel(hex, this);
        m_resultLabel->setAlignment(Qt::AlignCenter);
        m_resultLabel->setFont(QFont("monospace", 12));
        layout->addWidget(m_resultLabel);

        m_colorPreview = new QLabel(this);
        m_colorPreview->setFixedSize(80, 80);
        m_colorPreview->setAlignment(Qt::AlignCenter);
        m_colorPreview->setStyleSheet(QString("background-color: %1; border: 2px solid gray; border-radius: 8px;").arg(hex));
        layout->addWidget(m_colorPreview, 0, Qt::AlignCenter);

        m_copyBtn = new QPushButton("Copy HEX", this);
        connect(m_copyBtn, &QPushButton::clicked, this, [this]() {
            QApplication::clipboard()->setText(m_currentHex);
            m_status->setText("Copied " + m_currentHex);
        });
        layout->addWidget(m_copyBtn, 0, Qt::AlignCenter);

        m_pickBtn = new QPushButton("Pick Again", this);
        connect(m_pickBtn, &QPushButton::clicked, this, &PickerWindow::startPick);
        layout->addWidget(m_pickBtn, 0, Qt::AlignCenter);
    }

private Q_SLOTS:
    void startPick() {
        hide();
        QApplication::processEvents();

        QString hex = Screenshot::pickColorHex();
        if (hex.isEmpty()) {
            qApp->quit();
            return;
        }

        m_currentHex = hex;
        m_resultLabel->setText(hex);
        m_status->setText("Picked " + hex);
        m_colorPreview->setStyleSheet(QString("background-color: %1; border: 2px solid gray; border-radius: 8px;").arg(hex));
        show();
        raise();
        activateWindow();
    }

private:
    QLabel* m_status;
    QLabel* m_resultLabel;
    QLabel* m_colorPreview;
    QPushButton* m_copyBtn;
    QPushButton* m_pickBtn;
    QString m_currentHex;
};

#include "picker.moc"

void runPicker(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-picker");

    QString hex = Screenshot::pickColorHex();
    if (hex.isEmpty()) {
        return;
    }

    PickerWindow window(hex);
    window.show();

    app.exec();
}
