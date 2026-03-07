#ifndef GAMEMANAGER_H
#define GAMEMANAGER_H

#include <QObject>
#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QPixmap>
#include <QFileSystemWatcher>

// Wii U Game metadata structure
struct WiiUGame {
    QString id;              // Title ID (e.g., 00050000-10176900)
    QString name;            // Game name
    QString publisher;       // Publisher name
    QString region;          // Region (USA, EUR, JPN)
    QString path;            // Path to .rpx/.wud/.wux file
    QString iconPath;        // Path to icon/cover art
    QString version;         // Game version
    qint64 size;            // File size in bytes
    bool isInstalled;       // Is game installed/cached
    bool isDLC;             // Is DLC content
    bool isUpdate;          // Is update content
};

// Game list model for QML
class GameListModel : public QAbstractListModel
{
    Q_OBJECT
    
public:
    enum GameRoles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        PublisherRole,
        RegionRole,
        PathRole,
        IconRole,
        VersionRole,
        SizeRole,
        IsInstalledRole,
        IsDLCRole,
        IsUpdateRole
    };
    
    explicit GameListModel(QObject *parent = nullptr);
    
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    
    void addGame(const WiiUGame &game);
    void removeGame(const QString &id);
    void updateGame(const QString &id, const WiiUGame &game);
    const WiiUGame* getGame(int index) const;
    const WiiUGame* getGameById(const QString &id) const;
    void clear();
    
private:
    QList<WiiUGame> m_games;
};

// Main game manager
class GameManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(GameListModel* gameModel READ gameModel CONSTANT)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectedIndexChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool isScanning READ isScanning NOTIFY isScanningChanged)
    
public:
    explicit GameManager(QObject *parent = nullptr);
    ~GameManager();
    
    GameListModel* gameModel() { return &m_gameModel; }
    int selectedIndex() const { return m_selectedIndex; }
    void setSelectedIndex(int index);
    QString statusMessage() const { return m_statusMessage; }
    bool isScanning() const { return m_isScanning; }
    
    Q_INVOKABLE void scanGames();
    Q_INVOKABLE void launchGame(int index);
    Q_INVOKABLE void installGame(const QString &path);
    Q_INVOKABLE void removeGame(int index);
    Q_INVOKABLE void refreshGameList();
    Q_INVOKABLE void moveSelection(int direction);
    Q_INVOKABLE QString formatSize(qint64 bytes);
    
signals:
    void selectedIndexChanged();
    void statusMessageChanged();
    void isScanningChanged();
    void gameLaunched(const QString &gameId);
    void scanCompleted(int gamesFound);
    
private slots:
    void onDirectoryChanged(const QString &path);
    
private:
    GameListModel m_gameModel;
    int m_selectedIndex;
    QString m_statusMessage;
    bool m_isScanning;
    QFileSystemWatcher *m_watcher;
    
    void setStatusMessage(const QString &message);
    void setIsScanning(bool scanning);
    void scanDirectory(const QString &path);
    bool isValidGameFile(const QString &path);
    WiiUGame parseGameMetadata(const QString &path);
    QString extractTitleId(const QString &path);
    QPixmap loadGameIcon(const QString &gamePath);
};

#endif // GAMEMANAGER_H
