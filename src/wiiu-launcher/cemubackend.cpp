#include "cemubackend.h"
#include <QDebug>
#include <QFile>
#include <QRegularExpression>

CemuBackend::CemuBackend(QObject *parent)
    : QObject(parent)
    , m_cemuProcess(nullptr)
    , m_isRunning(false)
    , m_fps(0)
{
}

CemuBackend::~CemuBackend()
{
    if (m_cemuProcess && m_cemuProcess->state() == QProcess::Running) {
        m_cemuProcess->terminate();
        m_cemuProcess->waitForFinished(3000);
    }
}

void CemuBackend::setIsRunning(bool running)
{
    if (m_isRunning != running) {
        m_isRunning = running;
        emit isRunningChanged();
    }
}

void CemuBackend::setCurrentGame(const QString &game)
{
    if (m_currentGame != game) {
        m_currentGame = game;
        emit currentGameChanged();
    }
}

void CemuBackend::setFps(int fps)
{
    if (m_fps != fps) {
        m_fps = fps;
        emit fpsChanged();
    }
}

bool CemuBackend::launchGame(const QString &gamePath)
{
    if (m_isRunning) {
        emit emulationError("Emulation already running");
        return false;
    }
    
    if (!QFile::exists(gamePath)) {
        emit emulationError("Game file not found: " + gamePath);
        return false;
    }
    
    QString cemuExe = getCemuExecutable();
    if (!QFile::exists(cemuExe)) {
        emit emulationError("Cemu emulator not found");
        return false;
    }
    
    // Create process
    m_cemuProcess = new QProcess(this);
    
    // Connect signals
    connect(m_cemuProcess, &QProcess::started, this, &CemuBackend::onProcessStarted);
    connect(m_cemuProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &CemuBackend::onProcessFinished);
    connect(m_cemuProcess, &QProcess::errorOccurred, this, &CemuBackend::onProcessError);
    connect(m_cemuProcess, &QProcess::readyReadStandardOutput, this, &CemuBackend::onProcessOutput);
    connect(m_cemuProcess, &QProcess::readyReadStandardError, this, &CemuBackend::onProcessOutput);
    
    // Set environment
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("QT_QPA_PLATFORM", "eglfs");
    env.insert("MESA_GL_VERSION_OVERRIDE", "4.5");
    m_cemuProcess->setProcessEnvironment(env);
    
    // Build arguments
    QStringList args = buildCemuArguments(gamePath);
    
    // Start emulation
    qDebug() << "Launching Cemu:" << cemuExe << args;
    m_cemuProcess->start(cemuExe, args);
    
    setCurrentGame(gamePath);
    
    return true;
}

void CemuBackend::stopEmulation()
{
    if (m_cemuProcess && m_cemuProcess->state() == QProcess::Running) {
        qDebug() << "Stopping Cemu emulation";
        m_cemuProcess->terminate();
        
        if (!m_cemuProcess->waitForFinished(3000)) {
            m_cemuProcess->kill();
        }
    }
}

void CemuBackend::pauseEmulation()
{
    // Send pause signal to Cemu (if supported)
    emit logMessage("Pause not yet implemented");
}

void CemuBackend::resumeEmulation()
{
    // Send resume signal to Cemu (if supported)
    emit logMessage("Resume not yet implemented");
}

bool CemuBackend::isCemuInstalled()
{
    return QFile::exists(getCemuExecutable());
}

QString CemuBackend::getCemuVersion()
{
    QString cemuExe = getCemuExecutable();
    if (!QFile::exists(cemuExe)) {
        return "Not installed";
    }
    
    QProcess process;
    process.start(cemuExe, QStringList() << "--version");
    process.waitForFinished(3000);
    
    QString output = process.readAllStandardOutput();
    return output.trimmed();
}

void CemuBackend::configureGraphics(const QString &api, int resolution)
{
    // TODO: Write Cemu settings.xml
    qDebug() << "Graphics config:" << api << resolution;
}

void CemuBackend::configureController(int port, const QString &profile)
{
    // TODO: Write Cemu controller profile
    qDebug() << "Controller config:" << port << profile;
}

void CemuBackend::onProcessStarted()
{
    qDebug() << "Cemu process started";
    setIsRunning(true);
    emit emulationStarted();
    emit logMessage("Emulation started");
}

void CemuBackend::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    qDebug() << "Cemu process finished:" << exitCode << exitStatus;
    setIsRunning(false);
    setCurrentGame("");
    setFps(0);
    emit emulationStopped();
    
    if (exitStatus == QProcess::CrashExit) {
        emit emulationError("Cemu crashed");
    }
    
    // Cleanup
    m_cemuProcess->deleteLater();
    m_cemuProcess = nullptr;
}

void CemuBackend::onProcessError(QProcess::ProcessError error)
{
    QString errorMsg;
    switch (error) {
    case QProcess::FailedToStart:
        errorMsg = "Failed to start Cemu";
        break;
    case QProcess::Crashed:
        errorMsg = "Cemu crashed";
        break;
    case QProcess::Timedout:
        errorMsg = "Cemu timed out";
        break;
    default:
        errorMsg = "Unknown error";
        break;
    }
    
    qWarning() << "Cemu error:" << errorMsg;
    emit emulationError(errorMsg);
}

void CemuBackend::onProcessOutput()
{
    if (!m_cemuProcess) return;
    
    QString output = m_cemuProcess->readAllStandardOutput();
    QString error = m_cemuProcess->readAllStandardError();
    
    if (!output.isEmpty()) {
        parseCemuOutput(output);
        emit logMessage(output);
    }
    
    if (!error.isEmpty()) {
        emit logMessage("ERROR: " + error);
    }
}

QStringList CemuBackend::buildCemuArguments(const QString &gamePath)
{
    QStringList args;
    
    // Fullscreen mode
    args << "-f";
    
    // Game path
    args << "-g" << gamePath;
    
    // Graphics API (OpenGL for RPi)
    args << "--graphics-api" << "OpenGL";
    
    // Disable audio (optional, for performance)
    // args << "--disable-audio";
    
    return args;
}

QString CemuBackend::getCemuExecutable()
{
    // Check multiple possible locations
    QStringList paths = {
        "/opt/cafeos/bin/cemu",
        "/usr/local/bin/cemu",
        "/usr/bin/cemu"
    };
    
    for (const QString &path : paths) {
        if (QFile::exists(path)) {
            return path;
        }
    }
    
    return "/opt/cafeos/bin/cemu";
}

void CemuBackend::parseCemuOutput(const QString &output)
{
    // Parse FPS from Cemu output
    QRegularExpression fpsRegex("FPS: (\\d+)");
    QRegularExpressionMatch match = fpsRegex.match(output);
    
    if (match.hasMatch()) {
        int fps = match.captured(1).toInt();
        setFps(fps);
    }
}
