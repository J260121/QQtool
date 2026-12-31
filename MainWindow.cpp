#include "MainWindow.h"
#include <QApplication>
#include <QCloseEvent>
#include <QSpinBox>
#include <QLabel>
#include <QTableWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QRandomGenerator>
#include <QSqlQuery>
#include <QSqlError>
#include <QHeaderView>
#include <QDesktopServices>
#include <QUrl>
#include <QStandardPaths>
#include <QDir>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QDateTime>
#include <QStatusBar>

MainWindow::MainWindow(QWidget *parent):QMainWindow(parent) {
    setWindowTitle("QQ空间说说管理器 2.0");
    resize(820,650);
    auto *root=new QWidget; auto *v=new QVBoxLayout(root);
    auto *g=new QGroupBox("自动发表设置"); auto *form=new QFormLayout(g);
    auto *range=new QWidget; auto *rh=new QHBoxLayout(range); rh->setContentsMargins(0,0,0,0);
    auto makeSpin=[&](int val){auto *s=new QSpinBox;s->setRange(0,59);s->setValue(val);s->setFixedWidth(76);return s;};
    startHour_=makeSpin(2); startHour_->setRange(0,23);
    startMinute_=makeSpin(0);
    endHour_=makeSpin(6); endHour_->setRange(0,23);
    endMinute_=makeSpin(0);
    rh->addWidget(startHour_);rh->addWidget(new QLabel("时"));rh->addWidget(startMinute_);rh->addWidget(new QLabel("分"));
    rh->addSpacing(12);rh->addWidget(new QLabel("至"));rh->addSpacing(12);
    rh->addWidget(endHour_);rh->addWidget(new QLabel("时"));rh->addWidget(endMinute_);rh->addWidget(new QLabel("分"));rh->addStretch();
    form->addRow("每日发表时间窗口：",range);
    previewLabel_=new QLabel; previewLabel_->setStyleSheet("font-size:22px;font-weight:600;color:#1769aa;");
    form->addRow("本次固定内容：",previewLabel_);
    v->addWidget(g);
    auto *note=new QLabel("内容规则：每次随机生成一个 1000–2000（含边界）的整数，并将该数字作为整条说说。\n"
      "隐私目标：仅自己可见。发表后24小时提醒删除。程序使用本机定时器与SQLite记录，不收集QQ密码。");
    note->setWordWrap(true);note->setStyleSheet("padding:10px;background:#eef5ff;border-radius:6px;");
    v->addWidget(note);
    nextLabel_=new QLabel;statusLabel_=new QLabel("状态：初始化");
    v->addWidget(nextLabel_);v->addWidget(statusLabel_);
    auto *buttons=new QHBoxLayout;
    auto *save=new QPushButton("保存设置");auto *now=new QPushButton("立即生成并打开QQ空间");
    auto *regen=new QPushButton("重新随机生成");
    buttons->addWidget(save);buttons->addWidget(now);buttons->addWidget(regen);buttons->addStretch();v->addLayout(buttons);
    connect(save,&QPushButton::clicked,this,&MainWindow::saveSettings);
    connect(now,&QPushButton::clicked,this,&MainWindow::publishNow);
    connect(regen,&QPushButton::clicked,this,[this]{previewLabel_->setText(randomPost());});
    auto *hg=new QGroupBox("发表与删除记录");auto *hv=new QVBoxLayout(hg);
    history_=new QTableWidget(0,4);history_->setHorizontalHeaderLabels({"记录时间","内容","事件","状态"});
    history_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);history_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    hv->addWidget(history_);v->addWidget(hg);setCentralWidget(root);
    statusBar()->showMessage("关闭窗口将最小化到系统托盘；通过托盘菜单退出。");
    initDb();loadSettings();
    if(previewLabel_->text().isEmpty())previewLabel_->setText(randomPost());
    createTray();
    connect(&timer_,&QTimer::timeout,this,&MainWindow::tick);timer_.start(10000);
    scheduleNext();processDueDeletes();
}
MainWindow::~MainWindow(){if(db_.isOpen())db_.close();}
void MainWindow::initDb(){
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    db_=QSqlDatabase::addDatabase("QSQLITE");
    db_.setDatabaseName(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/shuoshuo_v2.sqlite");
    if(!db_.open()){QMessageBox::critical(this,"数据库错误",db_.lastError().text());return;}
    QSqlQuery q;
    q.exec("CREATE TABLE IF NOT EXISTS settings(k TEXT PRIMARY KEY,v TEXT)");
    q.exec("CREATE TABLE IF NOT EXISTS posts(id INTEGER PRIMARY KEY AUTOINCREMENT, content TEXT NOT NULL, published_at TEXT NOT NULL, delete_due TEXT NOT NULL, status TEXT NOT NULL)");
}
void MainWindow::loadSettings(){
    QSqlQuery q("SELECT k,v FROM settings");while(q.next()){
        const auto k=q.value(0).toString(),v=q.value(1).toString();
        if(k=="sh")startHour_->setValue(v.toInt());if(k=="sm")startMinute_->setValue(v.toInt());
        if(k=="eh")endHour_->setValue(v.toInt());if(k=="em")endMinute_->setValue(v.toInt());
    }
    QSqlQuery h("SELECT published_at,content,status,delete_due FROM posts ORDER BY id DESC LIMIT 100");
    while(h.next())addHistoryRow(h.value(0).toString(),h.value(1).toString(),h.value(2).toString()+" | 到期："+h.value(3).toString());
}
QString MainWindow::randomPost() const{return QString::number(QRandomGenerator::global()->bounded(1000,2001));}
void MainWindow::saveSettings(){
    const int a=startHour_->value()*60+startMinute_->value(),b=endHour_->value()*60+endMinute_->value();
    if(a>=b){QMessageBox::warning(this,"时间范围无效","开始时间必须早于结束时间。");return;}
    auto put=[](const QString&k,const QString&v){QSqlQuery q;q.prepare("INSERT INTO settings(k,v) VALUES(?,?) ON CONFLICT(k) DO UPDATE SET v=excluded.v");q.addBindValue(k);q.addBindValue(v);q.exec();};
    put("sh",QString::number(startHour_->value()));put("sm",QString::number(startMinute_->value()));
    put("eh",QString::number(endHour_->value()));put("em",QString::number(endMinute_->value()));
    scheduleNext();notify("设置已保存","每日随机发表时间窗口已更新。");
}
void MainWindow::scheduleNext(){
    const int a=startHour_->value()*60+startMinute_->value(),b=endHour_->value()*60+endMinute_->value();
    if(a>=b){nextLabel_->setText("时间范围无效：开始时间必须早于结束时间");return;}
    auto choose=[&](QDate d){int m=QRandomGenerator::global()->bounded(a,b+1);return QDateTime(d,QTime(m/60,m%60));};
    nextPublish_=choose(QDate::currentDate());if(nextPublish_<=QDateTime::currentDateTime())nextPublish_=choose(QDate::currentDate().addDays(1));
    nextLabel_->setText("下一次计划时间："+nextPublish_.toString("yyyy-MM-dd HH:mm:ss"));
}
void MainWindow::logEvent(const QString&content,const QString&status,const QDateTime&due){
    const auto now=QDateTime::currentDateTime();
    QSqlQuery q;q.prepare("INSERT INTO posts(content,published_at,delete_due,status) VALUES(?,?,?,?)");
    q.addBindValue(content);q.addBindValue(now.toString(Qt::ISODate));q.addBindValue(due.isValid()?due.toString(Qt::ISODate):"");q.addBindValue(status);q.exec();
    addHistoryRow(now.toString("yyyy-MM-dd HH:mm:ss"),content,status+(due.isValid()?" | 到期："+due.toString("yyyy-MM-dd HH:mm:ss"):""));
}
void MainWindow::addHistoryRow(const QString&t,const QString&c,const QString&s){
    int r=history_->rowCount();history_->insertRow(r);
    history_->setItem(r,0,new QTableWidgetItem(t));history_->setItem(r,1,new QTableWidgetItem(c));
    history_->setItem(r,2,new QTableWidgetItem(s.contains("删除")?"删除":"发表"));
    history_->setItem(r,3,new QTableWidgetItem(s));
}
void MainWindow::notify(const QString&t,const QString&m){
    if(tray_&&tray_->isVisible())tray_->showMessage(t,m,QSystemTrayIcon::Information,10000);
    else statusLabel_->setText("状态："+t+"："+m);
}
void MainWindow::publishNow(){
    previewLabel_->setText(randomPost());
    openDuePost();
}
void MainWindow::openDuePost(){
    if(promptOpen_)return;promptOpen_=true;
    QDesktopServices::openUrl(QUrl("https://qzone.qq.com/"));
    const QString content=previewLabel_->text();
    auto answer=QMessageBox::question(this,"发表确认",
      "已打开QQ空间。请在页面中发表下面的数字，并手动选择“仅自己可见”：\n\n"+content+
      "\n\n完成发表后点击“是”，程序才会开始24小时计时。",QMessageBox::Yes|QMessageBox::No);
    if(answer==QMessageBox::Yes){
        const auto due=QDateTime::currentDateTime().addSecs(24*60*60);
        logEvent(content,"已由用户确认发表；待24小时删除",due);
        notify("已登记发表","删除提醒时间："+due.toString("yyyy-MM-dd HH:mm"));
    }else notify("未确认发表","未启动24小时计时。");
    promptOpen_=false;
}
void MainWindow::confirmPublished(){}
void MainWindow::processDueDeletes(){
    QSqlQuery q("SELECT id,content FROM posts WHERE status='已由用户确认发表；待24小时删除' AND delete_due<>'' AND delete_due<='"+QDateTime::currentDateTime().toString(Qt::ISODate)+"'");
    while(q.next()){
        const qint64 id=q.value(0).toLongLong();const QString c=q.value(1).toString();
        QSqlQuery u;u.prepare("UPDATE posts SET status='删除提醒已触发' WHERE id=?");u.addBindValue(id);u.exec();
        QDesktopServices::openUrl(QUrl("https://qzone.qq.com/"));
        QMessageBox box(QMessageBox::Information,"24小时删除提醒",
          "以下说说已到期，请在QQ空间找到对应内容并删除：\n\n"+c+
          "\n\n删除完成后点击“已删除”。",QMessageBox::NoButton,this);
        auto *done=box.addButton("已删除",QMessageBox::AcceptRole);box.addButton("稍后处理",QMessageBox::RejectRole);box.exec();
        if(box.clickedButton()==done){QSqlQuery z;z.prepare("UPDATE posts SET status='已确认删除' WHERE id=?");z.addBindValue(id);z.exec();addHistoryRow(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"),c,"已确认删除");}
        else {QSqlQuery z;z.prepare("UPDATE posts SET status='删除待处理' WHERE id=?");z.addBindValue(id);z.exec();}
    }
}
void MainWindow::tick(){
    processDueDeletes();
    if(!nextPublish_.isNull()&&QDateTime::currentDateTime()>=nextPublish_&&!promptOpen_){
        previewLabel_->setText(randomPost());openDuePost();scheduleNext();
    }
}
void MainWindow::createTray(){
    tray_=new QSystemTrayIcon(QApplication::style()->standardIcon(QStyle::SP_ComputerIcon),this);
    trayMenu_=new QMenu(this);
    auto *show=trayMenu_->addAction("打开管理器");connect(show,&QAction::triggered,this,&MainWindow::showWindow);
    auto *publish=trayMenu_->addAction("立即生成并发表");connect(publish,&QAction::triggered,this,&MainWindow::publishNow);
    trayMenu_->addSeparator();auto *quit=trayMenu_->addAction("退出");connect(quit,&QAction::triggered,this,&MainWindow::quitApp);
    tray_->setContextMenu(trayMenu_);connect(tray_,&QSystemTrayIcon::activated,this,[this](QSystemTrayIcon::ActivationReason r){if(r==QSystemTrayIcon::Trigger)showWindow();});
    tray_->show();
}
void MainWindow::showWindow(){showNormal();raise();activateWindow();}
void MainWindow::quitApp(){tray_->hide();qApp->quit();}
void MainWindow::closeEvent(QCloseEvent *e){hide();e->ignore();notify("程序仍在后台运行","可从系统托盘重新打开或退出。");}
