#include "gamemanager.h"
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QStandardPaths>

// GameListModel Implementation
GameListModel::GameListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int GameListModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_games.count();
}

QVariant GameListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_games.count())
        return QVariant();
    
    const WiiUGame &game = m_games[index.row()];
    
    switch (role) {
    case IdRole: return game.id;
    case NameRole: return game.name;
    case PublisherRole: return game.publisher;
    case RegionRole: return game.region;
    case PathRole: return game.path;
    case IconRole: return game.iconPath;
    case VersionRole: return game.version;
    case SizeRole: return game.size;
    case IsInstalledRole: return game.isInstalled;
    case IsDLCRole: return game.isDLC;
    case IsUpdateRole: return game.isUpdate;
    default: return QVariant();
    }
}

QHash<int, QByteArray> GameListModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[IdRole] = "gameId";
    roles[NameRole] = "gameName";
    roles[PublisherRole] = "publisher";
    roles[RegionRole] = "region";
    roles[PathRole] = "gamePath";
    roles[IconRole] = "iconPath";
    roles[VersionRole] = "version";
    roles[SizeRole] = "size";
    roles[IsInstalledRole] = "isInstalled";
    roles[IsDLCRole] = "isDLC";
    roles[IsUpdateRole] = "isUpdate";
    return roles;
}

void GameListModel::addGame(const WiiUGame &game)
{
    beginInsertRows(QModelIndex(), m_games.count(), m_games.count());
    m_games.append(game);
    endInsertRows();
}

void GameListModel::removeGame(const QString &id)
{
    for (int i = 0; i < m_games.count(); ++i) {
        if (m_games[i].id == id) {
            beginRemoveRows(QModelIndex(), i, i);
            m_games.removeAt(i);
            endRemoveRows();
            break;
        }
    }
}

void GameListModel::updateGame(const QString &id, const WiiUGame &game)
{
    for (int i = 0; i < m_games.count(); ++i) {
        if (m_games[i].id == id) {
            m_games[i] = game;
            QModelIndex idx = index(i);
            emit dataChanged(idx, idx);
            break;
        }
    }
}

const WiiUGame* GameListModel::getGame(int index) const
{
    if (index >= 0 && index < m_games.count())
        return &m_games[index];
    return nullptr;
}

const WiiUGame* GameListModel::getGameById(const QString &id) const
{
    for (const auto &game : m_games) {
        if (game.id == id)
            return &game;
    }
    return nullptr;
}

void GameListModel::clear()
{
    beginResetModel();
    m_games.clear();
    endResetModel();
}

// GameManager Implementation
GameManager::GameManager(QObject *parent)
    : QObject(parent)
    , m_selectedIndex(0)
    , m_isScanning(false)
    , m_watcher(new QFileSystemWatcher(this))
{
    // Watch game directories
    QStringList watchPaths = {
        "/opt/cafeos/games",
        "/media/usb/games",
        "/home/games"
    };
    
    for (const QString &path : watchPaths) {
        QDir dir(path);
        if (dir.exists()) {
            m_watcher->addPath(path);
        }
    }
    
    connect(m_watcher, &QFileSystemWatcher::directoryChanged,
            this, &GameManager::onDirectoryChanged);
    
    // Initial scan
    refreshGameList();
}

GameManager::~GameManager()
{
}

void GameManager::setSelectedIndex(int index)
{
    if (m_selectedIndex != index && index >= 0 && index < m_gameModel.rowCount()) {
        m_selectedIndex = index;
        emit selectedIndexChanged();
    }
}

void GameManager::setStatusMessage(const QString &message)
{
    if (m_statusMessage != message) {
        m_statusMessage = message;
        emit statusMessageChanged();
        qDebug() << "GameManager:" << message;
    }
}

void GameManager::setIsScanning(bool scanning)
{
    if (m_isScanning != scanning) {
        m_isScanning = scanning;
        emit isScanningChanged();
    }
}

void GameManager::scanGames()
{
    setIsScanning(true);
    setStatusMessage("Scanning for Wii U games...");
    
    m_gameModel.clear();
    
    QStringList scanPaths = {
        "/opt/cafeos/games",
        "/media/usb/games",
        "/home/games"
    };
    
    int gamesFound = 0;
    for (const QString &path : scanPaths) {
        QDir dir(path);
        if (dir.exists()) {
            scanDirectory(path);
            gamesFound += m_gameModel.rowCount();
        }
    }
    
    setIsScanning(false);
    setStatusMessage(QString("Found %1 game(s)").arg(gamesFound));
    emit scanCompleted(gamesFound);
}

void GameManager::scanDirectory(const QString &path)
{
    QDir dir(path);
    QStringList filters = {"*.rpx", "*.wud", "*.wux", "*.iso"};
    
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files | QDir::Readable);
    
    for (const QFileInfo &fileInfo : files) {
        if (isValidGameFile(fileInfo.absoluteFilePath())) {
            WiiUGame game = parseGameMetadata(fileInfo.absoluteFilePath());
            m_gameModel.addGame(game);
        }
    }
    
    // Recursive scan subdirectories
    QFileInfoList subdirs = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &subdir : subdirs) {
        scanDirectory(subdir.absoluteFilePath());
    }
}

bool GameManager::isValidGameFile(const QString &path)
{
    QFileInfo fileInfo(path);
    return fileInfo.exists() && fileInfo.isReadable() && fileInfo.size() > 1024;
}

WiiUGame GameManager::parseGameMetadata(const QString &path)
{
    WiiUGame game;
    QFileInfo fileInfo(path);
    
    game.path = path;
    game.name = fileInfo.completeBaseName();
    game.id = extractTitleId(path);
    game.size = fileInfo.size();
    game.isInstalled = true;
    game.isDLC = path.contains("/dlc/", Qt::CaseInsensitive);
    game.isUpdate = path.contains("/update/", Qt::CaseInsensitive);
    game.publisher = "Unknown";
    game.region = "Unknown";
    game.version = "1.0.0";
    
    // Try to load icon
    QString iconPath = fileInfo.absolutePath() + "/meta/iconTex.tga";
    if (QFile::exists(iconPath)) {
        game.iconPath = iconPath;
    }
    
    return game;
}

QString GameManager::extractTitleId(const QString &path)
{
    // Try to extract title ID from path or filename
    // Format: 00050000-XXXXXXXX
    QString basename = QFileInfo(path).completeBaseName();
    
    // Simple extraction (would need proper RPX parsing in production)
    if (basename.length() >= 16) {
        return basename.left(16);
    }
    
    return QString("00050000-%1").arg(qHash(path), 8, 16, QChar('0'));
}

QPixmap GameManager::loadGameIcon(const QString &gamePath)
{
    // Load game icon from meta/iconTex.tga
    QFileInfo gameInfo(gamePath);
    QString iconPath = gameInfo.absolutePath() + "/meta/iconTex.tga";
    
    QPixmap icon;
    if (icon.load(iconPath)) {
        return icon.scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    return QPixmap();
}

void GameManager::launchGame(int index)
{
    const WiiUGame *game = m_gameModel.getGame(index);
    if (!game) {
        setStatusMessage("Invalid game selection");
        return;
    }
    
    setStatusMessage(QString("Launching %1...").arg(game->name));
    emit gameLaunched(game->id);
}

void GameManager::installGame(const QString &path)
{
    setStatusMessage(QString("Installing game from %1...").arg(path));
    
    // Copy game to /opt/cafeos/games
    QFileInfo sourceInfo(path);
    QString destPath = "/opt/cafeos/games/" + sourceInfo.fileName();
    
    // TODO: Implement file copy with progress
    
    refreshGameList();
}

void GameManager::removeGame(int index)
{
    const WiiUGame *game = m_gameModel.getGame(index);
    if (!game) return;
    
    setStatusMessage(QString("Removing %1...").arg(game->name));
    
    // Remove game file
    QFile::remove(game->path);
    
    // Remove from model
    m_gameModel.removeGame(game->id);
    
    setStatusMessage("Game removed");
}

void GameManager::refreshGameList()
{
    scanGames();
}

void GameManager::moveSelection(int direction)
{
    int newIndex = m_selectedIndex + direction;
    int totalGames = m_gameModel.rowCount();
    
    if (newIndex < 0)
        newIndex = totalGames - 1;
    else if (newIndex >= totalGames)
        newIndex = 0;
    
    setSelectedIndex(newIndex);
}

QString GameManager::formatSize(qint64 bytes)
{
    const qint64 KB = 1024;
    const qint64 MB = KB * 1024;
    const qint64 GB = MB * 1024;
    
    if (bytes >= GB)
        return QString("%1 GB").arg(bytes / (double)GB, 0, 'f', 2);
    else if (bytes >= MB)
        return QString("%1 MB").arg(bytes / (double)MB, 0, 'f', 1);
    else if (bytes >= KB)
        return QString("%1 KB").arg(bytes / (double)KB, 0, 'f', 0);
    else
        return QString("%1 B").arg(bytes);
}

void GameManager::onDirectoryChanged(const QString &path)
{
    qDebug() << "Directory changed:" << path;
    refreshGameList();
}
