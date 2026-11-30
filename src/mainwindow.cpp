#include "mainwindow.h"

#include <QComboBox>
#include <QCheckBox>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <QGroupBox>
#include <QDateTime>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    buildUi();
    applyStyle();
    connect(&refreshTimer_, &QTimer::timeout, this, &MainWindow::refreshDashboard);
    refreshTimer_.start(250);
    connect(&engine_, &Engine::updated, this, &MainWindow::refreshDashboard);
    setWindowTitle("CPU Load Balancer | Multithreaded Scheduler");
    resize(1200, 820);
}

MainWindow::~MainWindow() {
    refreshTimer_.stop();
    engine_.stop();
}

void MainWindow::buildUi() {
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setSpacing(12);

    auto *heading = new QHBoxLayout;
    auto *title = new QLabel("CPU LOAD BALANCER");
    title->setObjectName("title");
    auto *subtitle = new QLabel("Multithreaded scheduling • work stealing • priority aging");
    subtitle->setObjectName("subtitle");
    auto *titleCol = new QVBoxLayout;
    titleCol->addWidget(title);
    titleCol->addWidget(subtitle);
    heading->addLayout(titleCol);
    heading->addStretch();
    statusLabel_ = new QLabel("READY");
    statusLabel_->setObjectName("status");
    heading->addWidget(statusLabel_);
    root->addLayout(heading);

    auto *config = new QGroupBox("Simulation configuration");
    auto *configRow = new QHBoxLayout(config);
    policyBox_ = new QComboBox;
    policyBox_->addItems({"FCFS", "Round Robin", "Priority"});
    taskCountBox_ = new QSpinBox;
    taskCountBox_->setRange(1, 200);
    taskCountBox_->setValue(18);
    workerCountBox_ = new QSpinBox;
    workerCountBox_->setRange(1, 32);
    workerCountBox_->setValue(4);
    quantumBox_ = new QSpinBox;
    quantumBox_->setRange(50, 5000);
    quantumBox_->setSingleStep(50);
    quantumBox_->setValue(400);
    auto *autoScale = new QCheckBox("Auto-scale workers");
    autoScale->setChecked(true);
    auto *dynamic = new QCheckBox("Dynamic arrivals");
    dynamic->setChecked(true);
    autoScale->setObjectName("autoScale");
    dynamic->setObjectName("dynamic");
    configRow->addWidget(new QLabel("Algorithm"));
    configRow->addWidget(policyBox_);
    configRow->addWidget(new QLabel("Tasks"));
    configRow->addWidget(taskCountBox_);
    configRow->addWidget(new QLabel("Workers"));
    configRow->addWidget(workerCountBox_);
    configRow->addWidget(new QLabel("Quantum (ms)"));
    configRow->addWidget(quantumBox_);
    configRow->addWidget(autoScale);
    configRow->addWidget(dynamic);
    root->addWidget(config);

    auto *buttons = new QHBoxLayout;
    auto *startBtn = new QPushButton("▶  Start simulation");
    auto *pauseBtn = new QPushButton("Ⅱ  Pause");
    pauseButton_ = pauseBtn;
    auto *stopBtn = new QPushButton("■  Stop");
    auto *addBtn = new QPushButton("+  Add task");
    startBtn->setObjectName("primary");
    buttons->addWidget(startBtn);
    buttons->addWidget(pauseBtn);
    buttons->addWidget(stopBtn);
    buttons->addStretch();
    buttons->addWidget(new QLabel("New task burst (ms)"));
    newTaskBurstBox_ = new QSpinBox;
    newTaskBurstBox_->setRange(100, 30000);
    newTaskBurstBox_->setValue(1200);
    buttons->addWidget(newTaskBurstBox_);
    buttons->addWidget(new QLabel("Priority"));
    newTaskPriorityBox_ = new QSpinBox;
    newTaskPriorityBox_->setRange(1, 5);
    newTaskPriorityBox_->setValue(2);
    buttons->addWidget(newTaskPriorityBox_);
    buttons->addWidget(addBtn);
    root->addLayout(buttons);

    auto *metrics = new QHBoxLayout;
    auto makeMetric = [&](const QString &name, QLabel **value) {
        auto *box = new QGroupBox(name);
        auto *lay = new QVBoxLayout(box);
        *value = new QLabel("0");
        (*value)->setObjectName("metric");
        lay->addWidget(*value);
        metrics->addWidget(box);
    };
    makeMetric("Completed / Total", &tasksLabel_);
    makeMetric("Busy workers", &workersLabel_);
    makeMetric("Avg. waiting (ms)", &waitingLabel_);
    makeMetric("Avg. turnaround (ms)", &turnaroundLabel_);
    makeMetric("Throughput (tasks/s)", &throughputLabel_);
    makeMetric("Elapsed (s)", &elapsedLabel_);
    root->addLayout(metrics);

    auto *tables = new QHBoxLayout;
    auto *workerGroup = new QGroupBox("Worker monitor");
    auto *workerLayout = new QVBoxLayout(workerGroup);
    workerTable_ = new QTableWidget(0, 4);
    workerTable_->setHorizontalHeaderLabels({"Worker", "State", "Current task", "Utilization"});
    workerTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    workerTable_->verticalHeader()->hide();
    workerTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    workerLayout->addWidget(workerTable_);

    auto *taskGroup = new QGroupBox("Task queue and execution");
    auto *taskLayout = new QVBoxLayout(taskGroup);
    taskTable_ = new QTableWidget(0, 6);
    taskTable_->setHorizontalHeaderLabels({"Task", "Priority", "Burst (ms)", "Remaining", "Worker", "Status"});
    taskTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    taskTable_->verticalHeader()->hide();
    taskTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    taskLayout->addWidget(taskTable_);
    tables->addWidget(workerGroup, 1);
    tables->addWidget(taskGroup, 2);
    root->addLayout(tables, 1);

    auto *logGroup = new QGroupBox("Live system events");
    auto *logLayout = new QVBoxLayout(logGroup);
    logBox_ = new QPlainTextEdit;
    logBox_->setReadOnly(true);
    logBox_->setMaximumBlockCount(250);
    logBox_->setMaximumHeight(125);
    logLayout->addWidget(logBox_);
    root->addWidget(logGroup);

    setCentralWidget(central);

    connect(startBtn, &QPushButton::clicked, this, &MainWindow::startSimulation);
    connect(pauseBtn, &QPushButton::clicked, this, &MainWindow::pauseResume);
    connect(stopBtn, &QPushButton::clicked, this, &MainWindow::stopSimulation);
    connect(addBtn, &QPushButton::clicked, this, &MainWindow::addTask);
}

void MainWindow::applyStyle() {
    setStyleSheet(R"(
        QMainWindow, QWidget { background: #10141d; color: #e8edf5; font-family: "Segoe UI"; font-size: 10pt; }
        QGroupBox { border: 1px solid #30394a; border-radius: 9px; margin-top: 10px; padding: 10px; font-weight: 600; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 5px; color: #9eacc2; }
        QLabel#title { font-size: 22pt; font-weight: 800; color: #f3f6fb; letter-spacing: 1px; }
        QLabel#subtitle { color: #91a0b6; }
        QLabel#status { background: #183c35; color: #78e0bd; border-radius: 10px; padding: 8px 15px; font-weight: 700; }
        QLabel#metric { font-size: 19pt; font-weight: 700; color: #8cc8ff; }
        QComboBox, QSpinBox { background: #1a2230; border: 1px solid #39465b; border-radius: 5px; padding: 6px; min-width: 65px; }
        QPushButton { background: #263247; border: 1px solid #40516d; border-radius: 6px; padding: 9px 14px; font-weight: 600; }
        QPushButton:hover { background: #34445e; }
        QPushButton#primary { background: #2869b2; border-color: #438bd8; }
        QPushButton#primary:hover { background: #347fcf; }
        QTableWidget { background: #151c28; alternate-background-color: #1b2534; gridline-color: #30394a; border: 1px solid #30394a; border-radius: 6px; }
        QHeaderView::section { background: #202b3c; color: #b8c6d9; padding: 7px; border: none; font-weight: 700; }
        QPlainTextEdit { background: #0c1119; border: 1px solid #30394a; border-radius: 6px; color: #a9c7b7; font-family: Consolas; }
        QCheckBox { spacing: 6px; color: #cbd5e3; }
    )");
}

void MainWindow::startSimulation() {
    auto *autoScale = findChild<QCheckBox *>("autoScale");
    auto *dynamic = findChild<QCheckBox *>("dynamic");
    SchedulingPolicy policy = SchedulingPolicy::FCFS;
    if (policyBox_->currentIndex() == 1) policy = SchedulingPolicy::RoundRobin;
    if (policyBox_->currentIndex() == 2) policy = SchedulingPolicy::Priority;

    engine_.start(taskCountBox_->value(), workerCountBox_->value(),
                  quantumBox_->value(), policy,
                  autoScale && autoScale->isChecked(),
                  dynamic && dynamic->isChecked());
    pauseButton_->setText("Ⅱ  Pause");
    log(QString("Started %1 with %2 tasks and %3 workers.")
        .arg(policyName(policy)).arg(taskCountBox_->value()).arg(workerCountBox_->value()));
}

void MainWindow::pauseResume() {
    const auto s = engine_.snapshot();
    if (!s.running && !s.paused) return;
    if (s.paused) {
        engine_.resume();
        pauseButton_->setText("Ⅱ  Pause");
        log("Simulation resumed.");
    } else {
        engine_.pause();
        pauseButton_->setText("▶  Resume");
        log("Simulation paused.");
    }
}

void MainWindow::stopSimulation() {
    engine_.stop();
    pauseButton_->setText("Ⅱ  Pause");
    log("Simulation stopped.");
}

void MainWindow::addTask() {
    engine_.addTask(newTaskPriorityBox_->value(), newTaskBurstBox_->value());
}

void MainWindow::log(const QString &message) {
    logBox_->appendPlainText(QDateTime::currentDateTime().toString("hh:mm:ss") + "  " + message);
}

void MainWindow::refreshDashboard() {
    const EngineSnapshot s = engine_.snapshot();
    statusLabel_->setText(s.paused ? "PAUSED" : (s.running ? "RUNNING" : s.event == "Stopped" ? "STOPPED" : "READY / COMPLETE"));
    tasksLabel_->setText(QString("%1 / %2").arg(s.completedTasks).arg(s.totalTasks));
    workersLabel_->setText(QString::number(s.activeWorkers));
    waitingLabel_->setText(QString::number(s.averageWaitingMs, 'f', 1));
    turnaroundLabel_->setText(QString::number(s.averageTurnaroundMs, 'f', 1));
    throughputLabel_->setText(QString::number(s.throughput, 'f', 2));
    elapsedLabel_->setText(QString::number(s.elapsedSeconds, 'f', 1));

    workerTable_->setRowCount(s.workers.size());
    for (int i = 0; i < s.workers.size(); ++i) {
        const auto &w = s.workers[i];
        workerTable_->setItem(i, 0, new QTableWidgetItem(QString("Worker %1").arg(w.id + 1)));
        workerTable_->setItem(i, 1, new QTableWidgetItem(w.currentTask >= 0 ? "BUSY" : (w.active ? "IDLE" : "SCALED DOWN")));
        workerTable_->setItem(i, 2, new QTableWidgetItem(w.currentTask >= 0 ? QString("T%1").arg(w.currentTask) : "—"));
        workerTable_->setItem(i, 3, new QTableWidgetItem(QString("%1%").arg(w.utilization, 0, 'f', 1)));
    }

    taskTable_->setRowCount(s.tasks.size());
    for (int i = 0; i < s.tasks.size(); ++i) {
        const auto &t = s.tasks[i];
        taskTable_->setItem(i, 0, new QTableWidgetItem(QString("T%1").arg(t.id)));
        taskTable_->setItem(i, 1, new QTableWidgetItem(QString::number(t.priority)));
        taskTable_->setItem(i, 2, new QTableWidgetItem(QString::number(t.burstMs)));
        taskTable_->setItem(i, 3, new QTableWidgetItem(QString::number(t.remainingMs)));
        taskTable_->setItem(i, 4, new QTableWidgetItem(t.assignedWorker >= 0 ? QString("W%1").arg(t.assignedWorker + 1) : "—"));
        taskTable_->setItem(i, 5, new QTableWidgetItem(t.completed ? "COMPLETED" : (t.firstStartedAtMs >= 0 ? "RUNNING / READY" : "PENDING")));
    }
    if (!s.event.isEmpty() && s.event != lastEvent_) {
        lastEvent_ = s.event;
        log(s.event);
    }
}
