#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QClipboard>
#include <QTimer>
#include <QThread>
#include <tesseract/baseapi.h>
#include <leptonica/allheaders.h>
#include "../common/screenshot.hpp"
#include <iostream>

struct OCRResult {
    QString text;
    float confidence = 0;
    bool cancelled = false;
    bool failed = false;
    QString error;
};

static PIX* qImageToPix(const QImage& image) {
    QImage converted = image.convertToFormat(QImage::Format_RGB888);
    PIX* pix = pixCreate(converted.width(), converted.height(), 32);

    for (int y = 0; y < converted.height(); y++) {
        const uchar* line = converted.constScanLine(y);
        l_uint32* data = pixGetData(pix);
        l_int32 wpl = pixGetWpl(pix);
        l_uint32* prow = data + y * wpl;
        for (int x = 0; x < converted.width(); x++) {
            l_int32 r = line[x * 3];
            l_int32 g = line[x * 3 + 1];
            l_int32 b = line[x * 3 + 2];
            SET_DATA_BYTE(prow + x, COLOR_RED, r);
            SET_DATA_BYTE(prow + x, COLOR_GREEN, g);
            SET_DATA_BYTE(prow + x, COLOR_BLUE, b);
        }
    }
    return pix;
}

static OCRResult runCaptureAndOCR(tesseract::TessBaseAPI* tess) {
    ScreenshotResult ss = Screenshot::captureRegion();

    if (ss.cancelled) {
        return { .cancelled = true };
    }

    if (!ss.ok()) {
        return { .failed = true, .error = "No supported screenshot backend found." };
    }

    QImage image(ss.file);
    Screenshot::removeTempFile(ss.file);

    if (image.isNull()) {
        return { .failed = true, .error = "Failed to load screenshot." };
    }

    PIX* pix = qImageToPix(image);
    if (!pix) {
        return { .failed = true, .error = "Failed to convert image." };
    }

    tess->SetImage(pix);
    char* text = tess->GetUTF8Text();
    float confidence = tess->MeanTextConf();
    pixDestroy(&pix);

    if (!text) {
        return { .failed = true, .error = "No text detected." };
    }

    QString textResult = QString::fromUtf8(text);
    delete[] text;

    return { .text = textResult, .confidence = confidence };
}

class OCRWindow : public QWidget {
    Q_OBJECT
public:
    explicit OCRWindow(const OCRResult& result, QWidget* parent = nullptr) : QWidget(parent) {
        setWindowTitle("TuxSuite - OCR");
        setMinimumSize(600, 500);

        auto layout = new QVBoxLayout(this);

        auto topLayout = new QHBoxLayout();
        m_captureBtn = new QPushButton("Capture Again", this);
        m_captureBtn->setMinimumHeight(40);
        connect(m_captureBtn, &QPushButton::clicked, this, &OCRWindow::captureAndOCR);
        topLayout->addWidget(m_captureBtn);

        m_copyBtn = new QPushButton("Copy to Clipboard", this);
        m_copyBtn->setEnabled(false);
        connect(m_copyBtn, &QPushButton::clicked, this, &OCRWindow::copyToClipboard);
        topLayout->addWidget(m_copyBtn);
        layout->addLayout(topLayout);

        m_status = new QLabel(this);
        layout->addWidget(m_status);

        m_output = new QTextEdit(this);
        m_output->setReadOnly(true);
        layout->addWidget(m_output);

        m_tess = std::make_unique<tesseract::TessBaseAPI>();
        int rc = m_tess->Init(nullptr, "eng");
        if (rc != 0) {
            m_tess.reset();
        }

        displayResult(result);
    }

private Q_SLOTS:
    void captureAndOCR() {
        m_captureBtn->setEnabled(false);
        m_copyBtn->setEnabled(false);
        m_status->setText("Capturing...");

        QThread* thread = new QThread(this);
        thread->start();

        QTimer::singleShot(100, thread, [this, thread]() {
            OCRResult result = runCaptureAndOCR(m_tess.get());

            QMetaObject::invokeMethod(this, [this, result]() {
                displayResult(result);
            }, Qt::QueuedConnection);

            thread->quit();
            thread->wait();
            thread->deleteLater();
        });
    }

    void copyToClipboard() {
        QApplication::clipboard()->setText(m_output->toPlainText());
        m_status->setText("Copied to clipboard");
    }

private:
    void displayResult(const OCRResult& result) {
        if (result.cancelled) {
            qApp->quit();
            return;
        }

        if (result.failed) {
            m_status->setText("Error: " + result.error);
            m_captureBtn->setEnabled(true);
            m_copyBtn->setEnabled(false);
            m_output->clear();
            show();
            raise();
            activateWindow();
            return;
        }

        m_output->setText(result.text);
        m_status->setText(QString("OCR complete (confidence: %1%)").arg(result.confidence, 0, 'f', 1));
        m_copyBtn->setEnabled(true);
        m_captureBtn->setEnabled(true);
        show();
        raise();
        activateWindow();
    }

    std::unique_ptr<tesseract::TessBaseAPI> m_tess;
    QPushButton* m_captureBtn;
    QPushButton* m_copyBtn;
    QLabel* m_status;
    QTextEdit* m_output;
};

#include "ocr.moc"

void runOCR(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tuxsuite-ocr");

    auto tess = std::make_unique<tesseract::TessBaseAPI>();
    if (tess->Init(nullptr, "eng") != 0) {
        std::cerr << "Failed to initialize Tesseract" << std::endl;
        return;
    }

    OCRResult result = runCaptureAndOCR(tess.get());

    if (result.cancelled) {
        return;
    }

    OCRWindow window(result);

    app.exec();
}
