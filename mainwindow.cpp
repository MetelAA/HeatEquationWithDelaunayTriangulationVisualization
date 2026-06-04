#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "heatmapplayerwindow.h"
#include "SolutionController.h"
#include <QPushButton>
#include <optional>
#include <QMessageBox>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    connect(ui->nextButton, &QPushButton::clicked,
            this, &MainWindow::onNextButtonClicked);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::onNextButtonClicked()
{
    ui->errorLabel->clear();

    auto readPositiveDouble = [&](QLineEdit* edit, const QString& fieldName) -> std::optional<double> {
        bool ok = false;
        double value = edit->text().toDouble(&ok);
        if (!ok) {
            ui->errorLabel->setText(QString("Ошибка в поле «%1»: ожидается число.").arg(fieldName));
            ui->errorLabel->setVisible(true);
            return std::nullopt;
        }
        if (value <= 0.0) {
            ui->errorLabel->setText(QString("Ошибка в поле «%1»: значение должно быть положительным.").arg(fieldName));
            ui->errorLabel->setVisible(true);
            return std::nullopt;
        }
        return value;
    };

    auto width = readPositiveDouble(ui->widthEdit, "Ширина");
    if (!width) return;
    auto height = readPositiveDouble(ui->heightEdit, "Высота");
    if (!height) return;
    auto diffusivity = readPositiveDouble(ui->diffusivityEdit, "Коэффициент температуропроводности");
    if (!diffusivity) return;
    auto timeStep = readPositiveDouble(ui->timeStepEdit, "Шаг по времени");
    if (!timeStep) return;
    auto duration = readPositiveDouble(ui->durationEdit, "Длина эксперимента");

    auto checkTemperature = [&](QLineEdit* edit, const QString& fieldName) -> std::optional<double> {
        bool ok = false;
        double t = edit->text().toDouble(&ok);
        if (!ok) {
            ui->errorLabel->setText(QString("Ошибка в поле «%1»: ожидается число.").arg(fieldName));
            ui->errorLabel->setVisible(true);
            return std::nullopt;
        }
        if (t < -273.0 || t > 2000.0) {
            ui->errorLabel->setText(QString("Ошибка в поле «%1»: температура должна быть от -273 до 2000 °C.").arg(fieldName));
            ui->errorLabel->setVisible(true);
            return std::nullopt;
        }
        return t;
    };

    auto initTemp = checkTemperature(ui->initTempEdit, "Начальная температура плоскости");
    if (!initTemp) return;
    auto leftTemp = checkTemperature(ui->leftTempEdit, "Температура левой границы");
    if (!leftTemp) return;
    auto rightTemp = checkTemperature(ui->rightTempEdit, "Температура правой границы");
    if (!rightTemp) return;
    auto topTemp = checkTemperature(ui->topTempEdit, "Температура верхней границы");
    if (!topTemp) return;
    auto bottomTemp = checkTemperature(ui->bottomTempEdit, "Температура нижней границы");
    if (!bottomTemp) return;

    bool pointsOk = false;
    int vertexCount = ui->triangulationPointsEdit->text().toInt(&pointsOk);
    if (!pointsOk) {
        ui->errorLabel->setText("Ошибка в поле «Количество точек триангуляции»: ожидается целое число (int).");
        ui->errorLabel->setVisible(true);
        return;
    }
    if (vertexCount < 20) {
        ui->errorLabel->setText("Ошибка в поле «Количество точек триангуляции»: значение должно быть не менее 20.");
        ui->errorLabel->setVisible(true);
        return;
    }

    ui->errorLabel->setVisible(false);

    DTO::TemperatureInitValues tInit(initTemp.value(), leftTemp.value(), rightTemp.value(), topTemp.value(), bottomTemp.value());
    DTO::PlateParams plateParams(width.value(), height.value(), diffusivity.value(), tInit);


    SolutionController solution(vertexCount, plateParams, timeStep.value(), duration.value());


    DTO::AllDataResult allNumData = cereal_f::readFromFile(Constants::numericResultFile);

    qDebug() << allNumData.common_frames();

    auto* player = new HeatMapPlayerWindow(allNumData);
    player->setAttribute(Qt::WA_DeleteOnClose);   // окно удалится при закрытии

    // 3. Показать плеер и скрыть (или закрыть) главное окно
    this->hide();    // или this->close() если не нужно возвращаться
    player->show();


}