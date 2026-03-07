#ifndef CEMUBACKEND_H
#define CEMUBACKEND_H

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

// Cemu emulator backend
class CemuBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isRunning READ isRunning NOTIFY isRunningChanged)
    Q_PROPERTY(QString currentGame READ currentGame NOTIFY currentGameChanged)
    Q_PROPERTY(int fps READ fps NOTIFY fpsChanged)
    
public:
    explicit CemuBackend(QObject *parent = nullptr);
    ~CemuBackend();
    
    bool isRunning() const { return m_isRunning; }
    QString currentGame() const { return m_currentGame; }
    int fps() const { return m_fps; }
    
    Q_INVOKABLE bool launchGame(const QString &gamePath);
    Q_INVOKABLE void stopEmulation();
    Q_INVOKABLE void pauseEmulation();
    Q_INVOKABLE void resumeEmulation();
    Q_INVOKABLE bool isCemuInstalled();
    Q_INVOKABLE QString getCemuVersion();
    Q_INVOKABLE void configureGraphics(const QString &api, int resolution);
    Q_INVOKABLE void configureController(int port, const QString &profile);
    
signals:
    void isRunningChanged();
    void currentGameChanged();
    void fpsChanged();
    void emulationStarted();
    void emulationStopped();
    void emulationError(const QString &error);
    void logMessage(const QString &message);
    
private slots:
    void onProcessStarted();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);
    void onProcessOutput();
    
private:
    QProcess *m_cemuProcess;
    bool m_isRunning;
    QString m_currentGame;
    int m_fps;
    
    void setIsRunning(bool running);
    void setCurrentGame(const QString &game);
    void setFps(int fps);
    QStringList buildCemuArguments(const QString &gamePath);
    QString getCemuExecutable();
    void parseCemuOutput(const QString &output);
};

#endif // CEMUBACKEND_H
