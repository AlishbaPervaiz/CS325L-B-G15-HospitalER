#include <QApplication>
#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QFormLayout>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle("Admission & Triage");

    QLineEdit *nameBox = new QLineEdit;
    QSpinBox *severityBox = new QSpinBox;
    severityBox->setRange(1, 10);
    severityBox->setValue(5);

    QPushButton *admitButton = new QPushButton("Admit");
    QLabel *status = new QLabel("Enter patient details");

    QFormLayout *form = new QFormLayout;
    form->addRow("Patient name:", nameBox);
    form->addRow("Severity (1-10):", severityBox);

    QVBoxLayout *layout = new QVBoxLayout(&window);
    layout->addLayout(form);
    layout->addWidget(admitButton);
    layout->addWidget(status);

    QObject::connect(admitButton, &QPushButton::clicked, [=]() {
        if (nameBox->text().isEmpty()) {
            status->setText("Naam likhein");
            return;
        }
        status->setText("Admitted " + nameBox->text() +
                        " (severity " + QString::number(severityBox->value()) + ")");
    });

    window.show();
    return app.exec();
}
