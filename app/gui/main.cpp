// Shared Hospital ER window: Admission, Rooms, Lab and Mass Casualty tabs.
// Each module tab runs the real program from that module's folder.
#include <QtCore>
#include <QtWidgets>
#include <fcntl.h>
#include <mqueue.h>
#include <signal.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include "../../app/messages.h"
#include "../../app/mci_queues.h"

static QString moduleDir(const char *folder) {
    return QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../../" + folder);
}

// Base for a tab that runs one module program and reads its output line by line.
class ModuleTab : public QWidget {
public:
    ModuleTab(const QString &dir, const QString &exe) : dir_(dir), exe_(exe) {
        connect(&proc_, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
        connect(&proc_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                [this](int, QProcess::ExitStatus) { onStopped(); });
        startBtn_ = new QPushButton("Start module");
        stopBtn_ = new QPushButton("Stop module");
        stopBtn_->setEnabled(false);
        connect(startBtn_, &QPushButton::clicked, this, [this] { startProc(); });
        connect(stopBtn_, &QPushButton::clicked, this, [this] { stopProc(); });
        auto *controls = new QHBoxLayout;
        controls->addWidget(startBtn_);
        controls->addWidget(stopBtn_);
        controls->addStretch(1);
        root_ = new QVBoxLayout(this);
        root_->addLayout(controls);
    }

    ~ModuleTab() override {
        proc_.disconnect();
        if (proc_.state() != QProcess::NotRunning) {
            ::kill(static_cast<pid_t>(proc_.processId()), SIGINT);
            if (!proc_.waitForFinished(3000)) proc_.kill();
        }
    }

protected:
    // Derived tabs call this last, after adding their own widgets.
    void finish() {
        status_ = new QLabel("Not running. Start the modules in this order: Rooms, Lab, Admission.");
        log_ = new QPlainTextEdit;
        log_->setReadOnly(true);
        log_->setMaximumBlockCount(500);
        root_->addWidget(status_);
        root_->addWidget(log_);
    }

    virtual void onLine(const QString &line) = 0;

    void startProc() {
        if (proc_.state() != QProcess::NotRunning) return;
        proc_.setWorkingDirectory(dir_);
        // stdbuf -oL: the module flushes each line, so the panel sees it at once.
        proc_.start("stdbuf", {"-oL", dir_ + "/" + exe_});
        if (!proc_.waitForStarted(3000)) {
            status_->setText("Could not start " + exe_ + ". Run make in its folder first.");
            return;
        }
        startBtn_->setEnabled(false);
        stopBtn_->setEnabled(true);
        status_->setText("Running.");
    }

    void stopProc() {
        if (proc_.state() != QProcess::Running) return;
        ::kill(static_cast<pid_t>(proc_.processId()), SIGINT);   // every module stops cleanly on SIGINT
        status_->setText("Stopping...");
    }

    void onStopped() {
        startBtn_->setEnabled(true);
        stopBtn_->setEnabled(false);
        status_->setText("Module stopped.");
    }

    QProcess proc_;
    QString dir_, exe_;
    QVBoxLayout *root_ = nullptr;
    QPushButton *startBtn_ = nullptr, *stopBtn_ = nullptr;
    QLabel *status_ = nullptr;
    QPlainTextEdit *log_ = nullptr;

private:
    QString pending_;

    void readOutput() {
        pending_ += QString::fromUtf8(proc_.readAllStandardOutput());
        int nl;
        while ((nl = pending_.indexOf('\n')) >= 0) {
            QString line = pending_.left(nl).trimmed();
            pending_.remove(0, nl + 1);
            if (line.isEmpty()) continue;
            log_->appendPlainText(line);
            onLine(line);
        }
    }
};

// ---------- Admission (Module 1) ----------
class AdmissionTab : public ModuleTab {
public:
    AdmissionTab() : ModuleTab(moduleDir("module1-242743"), "admission") {
        name_ = new QLineEdit;
        sev_ = new QSpinBox;
        sev_->setRange(1, 10);
        sev_->setValue(5);
        auto *send = new QPushButton("Register patient");
        table_ = new QTableWidget(0, 4);
        table_->setHorizontalHeaderLabels({"Patient", "Priority", "Status", "Lab result"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        auto *form = new QFormLayout;
        form->addRow("Patient name", name_);
        form->addRow("Severity (1-10)", sev_);
        root_->addLayout(form);
        root_->addWidget(send);
        root_->addWidget(table_);
        connect(send, &QPushButton::clicked, this, [this] { registerPatient(); });
        connect(name_, &QLineEdit::returnPressed, this, [this] { registerPatient(); });
        finish();
    }

protected:
    void onLine(const QString &line) override {
        static const QRegularExpression lab("Lab result for patient (\\d+): (.*)");
        static const QRegularExpression ok("Admitted (.*) with priority (\\d)");
        static const QRegularExpression bad("Triage failed for (.*)");
        auto m = lab.match(line);
        if (m.hasMatch()) {
            int row = m.captured(1).toInt() - 1;          // patient 1 is row 0
            if (row >= 0 && row < table_->rowCount()) table_->item(row, 3)->setText(m.captured(2));
            return;
        }
        m = ok.match(line);
        if (m.hasMatch()) { setStatus(m.captured(1), m.captured(2), "Admitted"); return; }
        m = bad.match(line);
        if (m.hasMatch()) setStatus(m.captured(1), "-", "Triage failed");
    }

private:
    QLineEdit *name_ = nullptr;
    QSpinBox *sev_ = nullptr;
    QTableWidget *table_ = nullptr;

    void registerPatient() {
        QString patient = name_->text().trimmed();
        if (patient.isEmpty()) { status_->setText("Enter a patient name."); return; }
        startProc();
        if (proc_.state() != QProcess::Running) return;
        proc_.write((patient + "\n" + QString::number(sev_->value()) + "\n").toUtf8());
        int row = table_->rowCount();
        table_->insertRow(row);
        const QStringList cells = {patient, QString::number(sev_->value()), "Waiting", "-"};
        for (int c = 0; c < cells.size(); c++) table_->setItem(row, c, new QTableWidgetItem(cells[c]));
        name_->clear();
        name_->setFocus();
    }

    void setStatus(const QString &patient, const QString &priority, const QString &state) {
        for (int r = 0; r < table_->rowCount(); r++) {
            if (table_->item(r, 0)->text() == patient && table_->item(r, 2)->text() == "Waiting") {
                table_->item(r, 1)->setText(priority);
                table_->item(r, 2)->setText(state);
                return;
            }
        }
    }
};

// ---------- Rooms (Module 2) ----------
class RoomsTab : public ModuleTab {
public:
    RoomsTab() : ModuleTab(moduleDir("module2-242803"), "dispatcher") {
        table_ = new QTableWidget(5, 4);
        table_->setHorizontalHeaderLabels({"Room", "Size", "Status", "Patient / doctor"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        const int sizes[5] = {1, 1, 2, 2, 4};
        for (int r = 0; r < 5; r++) {
            table_->setItem(r, 0, new QTableWidgetItem(QString::number(r + 1)));
            table_->setItem(r, 1, new QTableWidgetItem(QString::number(sizes[r])));
            table_->setItem(r, 2, new QTableWidgetItem("Free"));
            table_->setItem(r, 3, new QTableWidgetItem("-"));
        }
        doctors_ = new QLabel("Doctors: -");
        root_->addWidget(doctors_);
        root_->addWidget(table_);
        finish();
    }

protected:
    void onLine(const QString &line) override {
        static const QRegularExpression doc("Doctor availability \\(1,2,3\\): ([01]{3})");
        static const QRegularExpression assign("Patient (\\d+): doctor (\\d+), room (\\d+)");
        static const QRegularExpression freed("Room (\\d+) is free again");
        auto m = doc.match(line);
        if (m.hasMatch()) {
            QString d = m.captured(1);
            QStringList parts;
            for (int i = 0; i < 3; i++)
                parts << QString("Doctor %1: %2").arg(i + 1).arg(d[i] == '1' ? "free" : "busy");
            doctors_->setText(parts.join("    "));
            return;
        }
        m = assign.match(line);
        if (m.hasMatch()) {
            setRoom(m.captured(3).toInt(), "Busy",
                    QString("Patient %1, doctor %2").arg(m.captured(1), m.captured(2)));
            return;
        }
        m = freed.match(line);
        if (m.hasMatch()) setRoom(m.captured(1).toInt(), "Free", "-");
    }

private:
    QTableWidget *table_ = nullptr;
    QLabel *doctors_ = nullptr;

    void setRoom(int room, const QString &state, const QString &who) {
        int row = room - 1;
        if (row < 0 || row >= table_->rowCount()) return;
        table_->item(row, 2)->setText(state);
        table_->item(row, 3)->setText(who);
    }
};

// ---------- Lab tests (Module 3) ----------
class LabTab : public ModuleTab {
public:
    LabTab() : ModuleTab(moduleDir("module3-242710"), "lab_manager") {
        patient_ = new QSpinBox;
        patient_->setRange(1, 999999);
        test_ = new QComboBox;
        test_->addItems({"cbc", "xray", "sugar"});
        prio_ = new QSpinBox;
        prio_->setRange(1, 3);
        prio_->setValue(3);
        auto *send = new QPushButton("Send request");
        auto *form = new QFormLayout;
        form->addRow("Patient ID", patient_);
        form->addRow("Test", test_);
        form->addRow("Priority (1 = urgent)", prio_);
        table_ = new QTableWidget(0, 3);
        table_->setHorizontalHeaderLabels({"Patient", "Status", "Result"});
        table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
        root_->addLayout(form);
        root_->addWidget(send);
        root_->addWidget(table_);
        connect(send, &QPushButton::clicked, this, [this] { sendRequest(); });
        finish();
    }

protected:
    void onLine(const QString &line) override {
        static const QRegularExpression start("\\[worker \\d+\\] starts patient (\\d+)");
        static const QRegularExpression done("Patient (\\d+): \\w+ result is (normal|abnormal)");
        static const QRegularExpression timeout("timed out for patient (\\d+)");
        static const QRegularExpression failed("Test failed for patient (\\d+)");
        auto m = start.match(line);
        if (m.hasMatch()) { setRow(m.captured(1).toInt(), "Processing", "-"); return; }
        m = done.match(line);
        if (m.hasMatch()) { setRow(m.captured(1).toInt(), "Done", m.captured(2)); return; }
        m = timeout.match(line);
        if (m.hasMatch()) { setRow(m.captured(1).toInt(), "Timed out", "-"); return; }
        m = failed.match(line);
        if (m.hasMatch()) setRow(m.captured(1).toInt(), "Failed", "-");
    }

private:
    QSpinBox *patient_ = nullptr, *prio_ = nullptr;
    QComboBox *test_ = nullptr;
    QTableWidget *table_ = nullptr;

    void sendRequest() {
        if (proc_.state() != QProcess::Running) { status_->setText("Start the lab module first."); return; }
        struct lab_request q;
        memset(&q, 0, sizeof q);
        q.patient_id = patient_->value();
        q.priority = prio_->value();
        QByteArray t = test_->currentText().toUtf8();
        strncpy(q.test, t.constData(), sizeof q.test - 1);
        int fd = open(FIFO_M2_M3, O_WRONLY | O_NONBLOCK);
        if (fd < 0) { status_->setText("Request queue not found. Is the lab module running?"); return; }
        ssize_t n = write(fd, &q, sizeof q);
           ::close(fd);
        if (n != (ssize_t)sizeof q) { status_->setText("Request was not sent."); return; }
        int row = table_->rowCount();
        table_->insertRow(row);
        table_->setItem(row, 0, new QTableWidgetItem(QString::number(q.patient_id)));
        table_->setItem(row, 1, new QTableWidgetItem("Waiting"));
        table_->setItem(row, 2, new QTableWidgetItem("-"));
        patient_->setValue(patient_->value() + 1);
    }

    void setRow(int id, const QString &state, const QString &result) {
        for (int r = table_->rowCount() - 1; r >= 0; r--) {
            if (table_->item(r, 0)->text().toInt() != id) continue;
            table_->item(r, 1)->setText(state);
            if (result != "-") table_->item(r, 2)->setText(result);
            return;
        }
    }
};

// ---------- Mass Casualty (controller) ----------
class MassCasualtyTab : public QWidget {
public:
    MassCasualtyTab() {
        auto *on = new QPushButton("Mass Casualty ON");
        auto *off = new QPushButton("Mass Casualty OFF");
        result_ = new QLabel("Sends ON/OFF to /er_ctrl_m1, /er_ctrl_m2 and /er_ctrl_m3. Start the modules first.");
        result_->setWordWrap(true);
        connect(on, &QPushButton::clicked, this, [this] { send("ON"); });
        connect(off, &QPushButton::clicked, this, [this] { send("OFF"); });
        auto *lay = new QVBoxLayout(this);
        lay->addWidget(on);
        lay->addWidget(off);
        lay->addWidget(result_);
        lay->addStretch(1);
    }

private:
    QLabel *result_ = nullptr;

    void send(const char *mode) {
        const char *queues[3] = {MQ_CTRL_M1, MQ_CTRL_M2, MQ_CTRL_M3};
        struct mq_attr attr;
        memset(&attr, 0, sizeof attr);
        attr.mq_maxmsg = MQ_MAX_MSG;
        attr.mq_msgsize = MQ_MSG_SIZE;
        QStringList lines;
        for (const char *name : queues) {
            mqd_t q = mq_open(name, O_CREAT | O_WRONLY | O_NONBLOCK, 0600, &attr);
            if (q == (mqd_t)-1) { lines << QString("%1: cannot open").arg(name); continue; }
            bool ok = mq_send(q, mode, strlen(mode) + 1, PRIO_CRITICAL) == 0;
            mq_close(q);
            lines << QString("%1: %2").arg(name, ok ? "sent" : "failed");
        }
        result_->setText(QString("Mass Casualty %1\n%2").arg(mode, lines.join("\n")));
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QTabWidget tabs;
    tabs.addTab(new AdmissionTab, "Admission");
    tabs.addTab(new RoomsTab, "Rooms");
    tabs.addTab(new LabTab, "Lab");
    tabs.addTab(new MassCasualtyTab, "Mass Casualty");
    tabs.setWindowTitle("Hospital Emergency Room");
    tabs.resize(900, 600);
    tabs.show();
    return app.exec();
}
