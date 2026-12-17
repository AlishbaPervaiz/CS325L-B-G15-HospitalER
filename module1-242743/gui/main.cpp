// Admission panel: a window on top of the real ./admission program.
#include <QtWidgets>

class AdmissionPanel : public QWidget {
public:
    AdmissionPanel() {
        setWindowTitle("Admission & Triage");
        resize(560, 420);

        name->setMaxLength(45);
        severity->setRange(1, 10);
        algorithm->addItems({"FCFS", "Priority Scheduling"});
        table->setHorizontalHeaderLabels({"Patient", "Severity", "Priority", "Status", "Lab result"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);

        auto *form = new QFormLayout;
        form->addRow("Patient name", name);
#ifdef HAS_AGE
        age->setRange(0, 120);
        form->addRow("Age", age);
#endif
        form->addRow("Severity (1-10)", severity);
        form->addRow("Algorithm", algorithm);

        auto *layout = new QVBoxLayout(this);
        layout->addLayout(form);
        layout->addWidget(button);
        layout->addWidget(table);
        layout->addWidget(status);

        connect(button, &QPushButton::clicked, this, [this] { registerPatient(); });
        connect(name, &QLineEdit::returnPressed, this, [this] { registerPatient(); });
        connect(&backend, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
    }

    ~AdmissionPanel() override {
        backend.disconnect();
        backend.closeWriteChannel();        // end of input: admission shuts down
        if (!backend.waitForFinished(15000))
            backend.kill();
    }

private:
    QLineEdit *name = new QLineEdit;
    QSpinBox *severity = new QSpinBox;
    QSpinBox *age = new QSpinBox;
    QComboBox *algorithm = new QComboBox;
    QPushButton *button = new QPushButton("Register patient");
    QTableWidget *table = new QTableWidget(0, 5);
    QLabel *status = new QLabel("Enter the first patient.");
    QProcess backend;

    bool startBackend() {
        if (backend.state() == QProcess::Running) return true;
        QString folder = QCoreApplication::applicationDirPath() + "/..";
        QStringList args;
        if (algorithm->currentIndex() == 1) args << "priority";
        backend.setWorkingDirectory(folder);
        backend.start(folder + "/admission", args);
        if (!backend.waitForStarted(3000)) {
            status->setText("Could not start ./admission. Run make first.");
            return false;
        }
        algorithm->setEnabled(false);       // fixed until the window is closed
        return true;
    }

    void registerPatient() {
        QString patient = name->text().trimmed();
        if (patient.isEmpty()) {
            status->setText("Enter a patient name.");
            return;
        }
        if (!startBackend()) return;

        QString input = patient + "\n";
#ifdef HAS_AGE
        input += QString::number(age->value()) + "\n";
#endif
        input += QString::number(severity->value()) + "\n";
        backend.write(input.toUtf8());

        int row = table->rowCount();
        table->insertRow(row);
        const QStringList cells = {patient, QString::number(severity->value()), "-", "Waiting", "-"};
        for (int c = 0; c < cells.size(); c++)
            table->setItem(row, c, new QTableWidgetItem(cells[c]));
        name->clear();
        name->setFocus();
        showCount();
    }

    void finish(const QString &patient, const QString &priority, const QString &state) {
        for (int r = 0; r < table->rowCount(); r++) {
            if (table->item(r, 0)->text() == patient && table->item(r, 3)->text() == "Waiting") {
                table->item(r, 2)->setText(priority);
                table->item(r, 3)->setText(state);
                break;
            }
        }
        showCount();
    }

    void showCount() {
        int waiting = 0;
        for (int r = 0; r < table->rowCount(); r++)
            if (table->item(r, 3)->text() == "Waiting") waiting++;
        status->setText(QString("Waiting: %1    Total registered: %2")
                        .arg(waiting).arg(table->rowCount()));
    }

    void readOutput() {
        static const QRegularExpression lab("Lab result for patient (\\d+): (.*)");
        static const QRegularExpression ok("Admitted (.*) with priority (\\d)");
        static const QRegularExpression bad("Triage failed for (.*)");
        while (backend.canReadLine()) {
            QString line = QString::fromUtf8(backend.readLine()).remove('\n');
            auto l = lab.match(line);
            int row = l.captured(1).toInt() - 1;     // patient id 1 is row 0
            if (l.hasMatch() && row >= 0 && row < table->rowCount())
                table->item(row, 4)->setText(l.captured(2));
            auto m = ok.match(line);
            if (m.hasMatch()) finish(m.captured(1), m.captured(2), "Admitted");
            m = bad.match(line);
            if (m.hasMatch()) finish(m.captured(1), "-", "Triage failed");
        }
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    AdmissionPanel panel;
    panel.show();
    return app.exec();
}
