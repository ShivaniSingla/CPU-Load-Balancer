#pragma once

#include "engine.h"
#include <QMainWindow>
#include <QTimer>

class QLabel;
class QPushButton;
class QComboBox;
class QSpinBox;
class QTableWidget;
class QProgressBar;
class QPlainTextEdit;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void startSimulation();
    void pauseResume();
    void stopSimulation();
    void addTask();
    void refreshDashboard();

private:
    void buildUi();
    void applyStyle();
    void log(const QString &message);

    Engine engine_;
    QTimer refreshTimer_;
    QLabel *statusLabel_ = nullptr;
    QLabel *tasksLabel_ = nullptr;
    QLabel *workersLabel_ = nullptr;
    QLabel *waitingLabel_ = nullptr;
    QLabel *turnaroundLabel_ = nullptr;
    QLabel *throughputLabel_ = nullptr;
    QLabel *elapsedLabel_ = nullptr;
    QComboBox *policyBox_ = nullptr;
    QSpinBox *taskCountBox_ = nullptr;
    QSpinBox *workerCountBox_ = nullptr;
    QSpinBox *quantumBox_ = nullptr;
    QSpinBox *newTaskBurstBox_ = nullptr;
    QSpinBox *newTaskPriorityBox_ = nullptr;
    QTableWidget *workerTable_ = nullptr;
    QTableWidget *taskTable_ = nullptr;
    QPlainTextEdit *logBox_ = nullptr;
    QPushButton *pauseButton_ = nullptr;
    QString lastEvent_;
};
