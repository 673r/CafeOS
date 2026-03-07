#include "shellcontroller.h"
#include <QDateTime>
#include <QProcess>
#include <QDebug>

// AppListModel Implementation
AppListModel::AppListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int AppListModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_apps.count();
}

QVariant AppListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_apps.count())
        return QVariant();
    
    const AppItem &app = m_apps[index.row()];
    
    switch (role) {
    case IdRole:
        return app.id;
    case NameRole:
        return app.name;
    case IconRole:
        return app.icon;
    case IsRunningRole:
        return app.isRunning;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> AppListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[IdRole] = "appId";
    roles[NameRole] = "appName";
    roles[IconRole] = "appIcon";
    roles[IsRunningRole] = "isRunning";
    return roles;
}

void AppListModel::addApp(const AppItem &app)
{
    beginInsertRows(QModelIndex(), m_apps.count(), m_apps.count());
    m_apps.append(app);
    endInsertRows();
}

void AppListModel::updateAppStatus(const QString &id, bool isRunning)
{
    for (int i = 0; i < m_apps.count(); ++i) {
        if (m_apps[i].id == id) {
            m_apps[i].isRunning = isRunning;
            QModelIndex idx = index(i);
            emit dataChanged(idx, idx, {IsRunningRole});
            break;
        }
    }
}

const AppItem* AppListModel::getApp(int index) const
{
    if (index >= 0 && index < m_apps.count())
        return &m_apps[index];
    return nullptr;
}

// ShellController Implementation
ShellController::ShellController(QObject *parent)
    : QObject(parent)
    , m_selectedIndex(0)
    , m_timeTimer(new QTimer(this))
{
    // Initialize time display
    updateTime();
    connect(m_timeTimer, &QTimer::timeout, this, &ShellController::updateTime);
    m_timeTimer->start(1000); // Update every second
    
    // Initialize default applications
    initializeDefaultApps();
    
    // Scan for additional applications
    scanApplications();
}

ShellController::~ShellController()
{
}

void ShellController::setSelectedIndex(int index)
{
    if (m_selectedIndex != index && index >= 0 && index < m_appModel.rowCount()) {
        m_selectedIndex = index;
        emit selectedIndexChanged();
    }
}

void ShellController::updateTime()
{
    QDateTime now = QDateTime::currentDateTime();
    QString newTime = now.toString("hh:mm");
    if (m_currentTime != newTime) {
        m_currentTime = newTime;
        emit currentTimeChanged();
    }
}

void ShellController::initializeDefaultApps()
{
    // Wii U Emulation - Primary app
    m_appModel.addApp({"wiiu", "Wii U Games", "🎮", "/opt/cafeos/bin/wiiu-launcher", false});
    
    // System applications
    m_appModel.addApp({"settings", "Settings", "⚙️", "/opt/cafeos/apps/settings", false});
    m_appModel.addApp({"browser", "Browser", "🌐", "/opt/cafeos/apps/browser", false});
    m_appModel.addApp({"files", "Files", "📁", "/opt/cafeos/apps/files", false});
    m_appModel.addApp({"terminal", "Terminal", "⌨️", "/usr/bin/bash", false});
    m_appModel.addApp({"media", "Media Player", "🎵", "/opt/cafeos/apps/media", false});
    m_appModel.addApp({"network", "Network", "📡", "/opt/cafeos/apps/network", false});
    m_appModel.addApp({"power", "Power", "⚡", "/opt/cafeos/apps/power", false});
}

void ShellController::scanApplications()
{
    // Future: Scan /opt/cafeos/apps for additional applications
    qDebug() << "Application scan completed";
}

void ShellController::launchApp(int index)
{
    const AppItem *app = m_appModel.getApp(index);
    if (!app) {
        qWarning() << "Invalid app index:" << index;
        return;
    }
    
    qDebug() << "Launching app:" << app->name;
    
    // Special handling for system functions
    if (app->id == "power") {
        // Show power menu (shutdown/reboot)
        emit appLaunched("Power Menu");
        return;
    }
    
    // Launch external application
    if (!app->execPath.isEmpty()) {
        QProcess *process = new QProcess(this);
        process->start(app->execPath);
        
        if (process->waitForStarted(3000)) {
            m_appModel.updateAppStatus(app->id, true);
            emit appLaunched(app->name);
            
            // Monitor process completion
            connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, app](int exitCode, QProcess::ExitStatus exitStatus) {
                Q_UNUSED(exitCode);
                Q_UNUSED(exitStatus);
                m_appModel.updateAppStatus(app->id, false);
            });
        } else {
            qWarning() << "Failed to launch:" << app->execPath;
            delete process;
        }
    }
}

void ShellController::moveSelection(int direction)
{
    int newIndex = m_selectedIndex + direction;
    int totalApps = m_appModel.rowCount();
    
    // Wrap around
    if (newIndex < 0)
        newIndex = totalApps - 1;
    else if (newIndex >= totalApps)
        newIndex = 0;
    
    setSelectedIndex(newIndex);
}

void ShellController::shutdown()
{
    qDebug() << "Shutting down system...";
    QProcess::execute("systemctl", QStringList() << "poweroff");
}

void ShellController::reboot()
{
    qDebug() << "Rebooting system...";
    QProcess::execute("systemctl", QStringList() << "reboot");
}
