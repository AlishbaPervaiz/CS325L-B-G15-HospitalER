// Lab Tests panel: a window on top of the real ./lab_manager program.
#include <QtWidgets>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <unistd.h>
#include "../../app/messages.h"

class LabPanel : public QWidget {
public:
    LabPanel() {
        setWindowTitle("Lab Tests");
        resize(640, 480);

        patient->setRange(1, 999999);
        test->addItems({"cbc", "xray", "sugar"});
        priority->setRange(1, 3);
        priority->setValue(3);

        table->setColumnCount(4);
        table->setHorizontalHeaderLabels({"Patient", "Test", "Status", "Result"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        log->setReadOnly(true);

        auto *form = new QFormLayout;
        form->addRow("Patient ID", patient);
        form->addRow("Test", test);
        form->addRow("Priority (1 = urgent)", priority);

        auto *buttons = new QHBoxLayout;
        buttons->addWidget(startButton);
        buttons->addWidget(stopButton);
        buttons->addWidget(sendButton);

        auto *layout = new QVBoxLayout(this);
        layout->addLayout(form);
        layout->addLayout(buttons);
        layout->addWidget(table);
        layout->addWidget(status);
        layout->addWidget(log);

        stopButton->setEnabled(false);
        connect(startButton, &QPushButton::clicked, this, [this] { startBackend(); });
        connect(stopButton, &QPushButton::clicked, this, [this] { stopBackend(); });
        connect(sendButton, &QPushButton::clicked, this, [this] { sendRequest(); });
        connect(&backend, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
        connect(&backend, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int, QProcess::ExitStatus) {
                    startButton->setEnabled(true);
                    stopButton->setEnabled(false);
                    status->setText("Lab module stopped.");
                });
    }

    ~LabPanel() override {
        backend.disconnect();
        if (backend.state() != QProcess::NotRunning) {
            ::kill(static_cast<pid_t>(backend.processId()), SIGINT);
            if (!backend.waitForFinished(3000))
                backend.kill();
        }
    }

private:
    QSpinBox *patient = new QSpinBox;
    QComboBox *test = new QComboBox;
    QSpinBox *priority = new QSpinBox;
    QPushButton *startButton = new QPushButton("Start lab module");
    QPushButton *stopButton = new QPushButton("Stop");
    QPushButton *sendButton = new QPushButton("Send request");
    QTableWidget *table = new QTableWidget(0, 4);
    QLabel *status = new QLabel("Press Start lab module, then send a request.");
    QPlainTextEdit *log = new QPlainTextEdit;
    QProcess backend;
    QString pending;   // partial line from the process

    void startBackend() {
        if (backend.state() == QProcess::Running) return;
        QString folder = QCoreApplication::applicationDirPath() + "/..";
        backend.setWorkingDirectory(folder);     // test_worker and result_handler are here
        backend.start(folder + "/lab_manager");
        if (!backend.waitForStarted(3000)) {
            status->setText("Could not start ./lab_manager. Build it first.");
            return;
        }
        startButton->setEnabled(false);
        stopButton->setEnabled(true);
        status->setText("Lab module running.");
    }

    void stopBackend() {
        if (backend.state() != QProcess::Running) return;
        ::kill(static_cast<pid_t>(backend.processId()), SIGINT);   // lab_manager stops cleanly
        status->setText("Stopping...");
    }

    void sendRequest() {
        if (backend.state() != QProcess::Running) {
            status->setText("Start the lab module first.");
            return;
        }
        struct lab_request q;
        std::memset(&q, 0, sizeof q);
        q.patient_id = patient->value();
        q.priority = priority->value();
        QByteArray name = test->currentText().toUtf8();
        std::strncpy(q.test, name.constData(), sizeof q.test - 1);

        int fd = ::open(FIFO_M2_M3, O_WRONLY | O_NONBLOCK);
        if (fd < 0) {
            status->setText("Could not reach the request queue. Is the lab module running?");
            return;
        }
        ssize_t n = ::write(fd, &q, sizeof q);
        ::close(fd);
        if (n != (ssize_t)sizeof q) {
            status->setText("Request was not sent.");
            return;
        }

        int row = table->rowCount();
        table->insertRow(row);
        table->setItem(row, 0, new QTableWidgetItem(QString::number(q.patient_id)));
        table->setItem(row, 1, new QTableWidgetItem(test->currentText()));
        table->setItem(row, 2, new QTableWidgetItem("Waiting"));
        table->setItem(row, 3, new QTableWidgetItem("-"));
        status->setText(QString("Request sent for patient %1").arg(q.patient_id));
        patient->setValue(patient->value() + 1);
    }

    // Updates the newest row of this patient.
    void setRow(int id, const QString &state, const QString &result) {
        for (int r = table->rowCount() - 1; r >= 0; r--) {
            if (table->item(r, 0)->text().toInt() != id) continue;
            if (!state.isEmpty()) table->item(r, 2)->setText(state);
            if (!result.isEmpty()) table->item(r, 3)->setText(result);
            return;
        }
    }

    void handleLine(const QString &line) {
        log->appendPlainText(line);
        static const QRegularExpression start_re("\\[worker \\d+\\] starts patient (\\d+)");
        static const QRegularExpression done_re("Patient (\\d+): (\\w+) result is (normal|abnormal)");
        static const QRegularExpression timeout_re("Test timed out for patient (\\d+)");
        static const QRegularExpression failed_re("Test failed for patient (\\d+)");

        auto m = start_re.match(line);
        if (m.hasMatch()) { setRow(m.captured(1).toInt(), "Processing", ""); return; }
        m = done_re.match(line);
        if (m.hasMatch()) { setRow(m.captured(1).toInt(), "Done", m.captured(3)); return; }
        m = timeout_re.match(line);
        if (m.hasMatch()) { setRow(m.captured(1).toInt(), "Timed out", "-"); return; }
        m = failed_re.match(line);
        if (m.hasMatch()) setRow(m.captured(1).toInt(), "Failed", "-");
    }

    void readOutput() {
        pending += QString::fromUtf8(backend.readAllStandardOutput());
        int nl;
        while ((nl = pending.indexOf('\n')) >= 0) {
            QString line = pending.left(nl).trimmed();
            pending.remove(0, nl + 1);
            if (!line.isEmpty()) handleLine(line);
        }
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    LabPanel panel;
    panel.show();
    return app.exec();
}
