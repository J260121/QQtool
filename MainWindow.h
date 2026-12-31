#pragma once
#include <QMainWindow>
#include <QDateTime>
#include <QTimer>
#include <QSqlDatabase>
class QSpinBox; class QLabel; class QTableWidget; class QSystemTrayIcon; class QMenu; class QAction;
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent=nullptr);
    ~MainWindow();
protected:
    void closeEvent(QCloseEvent *event) override;
private slots:
    void tick();
    void saveSettings();
    void publishNow();
    void confirmPublished();
    void openDuePost();
    void showWindow();
    void quitApp();
private:
    void initDb();
    void loadSettings();
    void logEvent(const QString &kind,const QString &status,const QDateTime &due={});
    void addHistoryRow(const QString&,const QString&,const QString&);
    void scheduleNext();
    void createTray();
    void notify(const QString&,const QString&);
    void processDueDeletes();
    QString randomPost() const;
    QSpinBox *startHour_, *startMinute_, *endHour_, *endMinute_;
    QLabel *nextLabel_, *statusLabel_, *previewLabel_;
    QTableWidget *history_;
    QSystemTrayIcon *tray_=nullptr;
    QMenu *trayMenu_=nullptr;
    QTimer timer_;
    QSqlDatabase db_;
    QDateTime nextPublish_;
    bool promptOpen_=false;
};
