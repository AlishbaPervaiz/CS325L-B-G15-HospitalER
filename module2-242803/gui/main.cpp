// Doctors & Rooms panel: a window on top of the real ./dispatcher program.
#include <QtWidgets>
#include <signal.h>
#include <sys/types.h>

class RoomsPanel : public QWidget {
public:
    RoomsPanel() {
        setWindowTitle("Doctors & Rooms");
        resize(620, 460);

        table->setColumnCount(4);
        table->setHorizontalHeaderLabels({"Room", "Size", "Status", "Patient / doctor"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setRowCount(5);
        const int sizes[5] = {1, 1, 2, 2, 4};          // same as assignment.h
        for (int r = 0; r < 5; r++) {
            table->setItem(r, 0, new QTableWidgetItem(QString::number(r + 1)));
            table->setItem(r, 1, new QTableWidgetItem(QString::number(sizes[r])));
            table->setItem(r, 2, new QTableWidgetItem("Free"));
            table->setItem(r, 3, new QTableWidgetItem("-"));
        }

        log->setReadOnly(true);

        auto *top = new QHBoxLayout;
        top->addWidget(startButton);
        top->addWidget(stopButton);
        top->addWidget(doctorsLabel, 1);

        auto *layout = new QVBoxLayout(this);
        layout->addLayout(top);
        layout->addWidget(table);
        layout->addWidget(status);
        layout->addWidget(log);

        stopButton->setEnabled(false);
        connect(startButton, &QPushButton::clicked, this, [this] { startBackend(); });
        connect(stopButton, &QPushButton::clicked, this, [this] { stopBackend(); });
        connect(&backend, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
        connect(&backend, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this](int, QProcess::ExitStatus) {
                    startButton->setEnabled(true);
                    stopButton->setEnabled(false);
                    status->setText("Rooms module stopped.");
                });
    }

    ~RoomsPanel() override {
        backend.disconnect();
        if (backend.state() != QProcess::NotRunning) {
            ::kill(static_cast<pid_t>(backend.processId()), SIGINT);
            if (!backend.waitForFinished(3000))
                backend.kill();
        }
    }

private:
    QTableWidget *table = new QTableWidget;
    QPushButton *startButton = new QPushButton("Start rooms module");
    QPushButton *stopButton = new QPushButton("Stop");
    QLabel *doctorsLabel = new QLabel("Doctors: -");
    QLabel *status = new QLabel("Press Start, then send patients from Module 1.");
    QPlainTextEdit *log = new QPlainTextEdit;
    QProcess backend;
    QString pending;   // partial line from the process

    void startBackend() {
        if (backend.state() == QProcess::Running) return;
        // stdbuf -oL makes the child flush each line, so the panel sees it at once.
        QString folder = QCoreApplication::applicationDirPath() + "/..";
        backend.setWorkingDirectory(folder);     // dispatcher reads doctors.txt from here
        backend.start("stdbuf", {"-oL", folder + "/dispatcher"});
        if (!backend.waitForStarted(3000)) {
            status->setText("Could not start ./dispatcher. Run make in module2-242803 first.");
            return;
        }
        startButton->setEnabled(false);
        stopButton->setEnabled(true);
        status->setText("Running. Waiting for patients from Module 1...");
    }

    void stopBackend() {
        if (backend.state() != QProcess::Running) return;
        ::kill(static_cast<pid_t>(backend.processId()), SIGINT);   // dispatcher stops cleanly
        status->setText("Stopping...");
    }

    void setRoom(int room, const QString &state, const QString &who) {
        int row = room - 1;
        if (row < 0 || row >= table->rowCount()) return;
        table->item(row, 2)->setText(state);
        table->item(row, 3)->setText(who);
    }

    void handleLine(const QString &line) {
        log->appendPlainText(line);
        static const QRegularExpression doctors_re("Doctor availability \\(1,2,3\\): ([01]{3})");
        static const QRegularExpression assign_re(
            "Patient (\\d+): doctor (\\d+), room (\\d+) \\(size (\\d+), needs (\\d+)\\)");
        static const QRegularExpression free_re("Room (\\d+) is free again");
        static const QRegularExpression wait_re("All rooms busy, patient (\\d+) waits");
        static const QRegularExpression none_re("No suitable room for patient (\\d+)");

        auto m = doctors_re.match(line);
        if (m.hasMatch()) {
            QString d = m.captured(1);
            QStringList parts;
            for (int i = 0; i < 3; i++)
                parts << QString("Doctor %1: %2").arg(i + 1).arg(d[i] == '1' ? "free" : "busy");
            doctorsLabel->setText(parts.join("    "));
            return;
        }
        m = assign_re.match(line);
        if (m.hasMatch()) {
            setRoom(m.captured(3).toInt(), "Busy",
                    QString("Patient %1, doctor %2").arg(m.captured(1), m.captured(2)));
            status->setText(QString("Patient %1 assigned to room %2").arg(m.captured(1), m.captured(3)));
            return;
        }
        m = free_re.match(line);
        if (m.hasMatch()) {
            setRoom(m.captured(1).toInt(), "Free", "-");
            return;
        }
        m = wait_re.match(line);
        if (m.hasMatch()) {
            status->setText(QString("Patient %1 waiting: all rooms busy").arg(m.captured(1)));
            return;
        }
        m = none_re.match(line);
        if (m.hasMatch()) {
            status->setText(QString("Patient %1 has no suitable room").arg(m.captured(1)));
        }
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
    RoomsPanel panel;
    panel.show();
    return app.exec();
}
