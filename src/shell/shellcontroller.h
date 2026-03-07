#ifndef SHELLCONTROLLER_H
#define SHELLCONTROLLER_H

#include <QObject>
#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QTimer>

// Application item structure
struct AppItem {
    QString id;
    QString name;
    QString icon;
    QString execPath;
    bool isRunning;
};

// Application list model for QML
class AppListModel : public QAbstractListModel
{
    Q_OBJECT
    
public:
    enum AppRoles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        IconRole,
        IsRunningRole
    };
    
    explicit AppListModel(QObject *parent = nullptr);
    
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    
    void addApp(const AppItem &app);
    void updateAppStatus(const QString &id, bool isRunning);
    const AppItem* getApp(int index) const;
    
private:
    QList<AppItem> m_apps;
};

// Main shell controller
class ShellController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(AppListModel* appModel READ appModel CONSTANT)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectedIndexChanged)
    Q_PROPERTY(QString currentTime READ currentTime NOTIFY currentTimeChanged)
    
public:
    explicit ShellController(QObject *parent = nullptr);
    ~ShellController();
    
    AppListModel* appModel() { return &m_appModel; }
    int selectedIndex() const { return m_selectedIndex; }
    void setSelectedIndex(int index);
    QString currentTime() const { return m_currentTime; }
    
    Q_INVOKABLE void launchApp(int index);
    Q_INVOKABLE void moveSelection(int direction); // -1 left, 1 right, -4 up, 4 down
    Q_INVOKABLE void shutdown();
    Q_INVOKABLE void reboot();
    
signals:
    void selectedIndexChanged();
    void currentTimeChanged();
    void appLaunched(const QString &appName);
    
private slots:
    void updateTime();
    void scanApplications();
    
private:
    AppListModel m_appModel;
    int m_selectedIndex;
    QString m_currentTime;
    QTimer *m_timeTimer;
    
    void initializeDefaultApps();
};

#endif // SHELLCONTROLLER_H
