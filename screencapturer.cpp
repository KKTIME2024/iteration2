#include "screencapturer.h"
#include <QDateTime>
#include <QDir>
#include <QDebug>

ScreenCapturer::ScreenCapturer(QObject *parent)
    : QObject(parent)
    , m_ffmpegProcess(nullptr)
    , m_isCapturing(false)
{
    // 创建进程对象
    m_ffmpegProcess = new QProcess(this);
    
    // 设置进程通道模式
    m_ffmpegProcess->setProcessChannelMode(QProcess::MergedChannels);
    
    // 连接信号槽
    connect(m_ffmpegProcess, &QProcess::readyRead, this, &ScreenCapturer::handleProcessOutput);
    connect(m_ffmpegProcess, &QProcess::errorOccurred, this, &ScreenCapturer::handleProcessError);
    connect(m_ffmpegProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), 
            this, &ScreenCapturer::handleProcessFinished);
}

ScreenCapturer::~ScreenCapturer()
{
    // 确保在析构前停止录制
    if (isCapturing()) {
        stopCapture();
    }
    
    delete m_ffmpegProcess;
}

// 开始屏幕录制
void ScreenCapturer::startCapture()
{
    // 检查是否已经在录制
    if (m_isCapturing) {
        return;
    }
    
    // 仅更新状态，不执行实际屏幕录制操作
    m_isCapturing = true;
    
    // 发出录制开始信号
    emit captureStarted();
    emit outputReady("Screen capture started (function disabled)");
    
    qDebug() << "Screen capture started (function disabled)";
}

// 停止屏幕录制
void ScreenCapturer::stopCapture()
{
    // 检查是否在录制
    if (!m_isCapturing) {
        return;
    }
    
    // 仅更新状态，不执行实际停止录制操作
    m_isCapturing = false;
    
    // 发出录制停止信号
    emit captureStopped(m_outputFilePath);
    emit outputReady("Screen capture stopped (function disabled)");
    
    qDebug() << "Screen capture stopped (function disabled)";
}

// 检查是否正在录制
bool ScreenCapturer::isCapturing() const
{
    return m_isCapturing;
}

// 获取录制的文件路径
QString ScreenCapturer::getOutputFilePath() const
{
    return m_outputFilePath;
}

// 处理进程输出
void ScreenCapturer::handleProcessOutput()
{
    // 读取进程输出
    QString output = m_ffmpegProcess->readAllStandardOutput();
    
    // 发出输出信号
    emit outputReady(output);
    
    // 调试输出
    qDebug() << "FFmpeg output:" << output;
}

// 处理进程错误
void ScreenCapturer::handleProcessError(QProcess::ProcessError error)
{
    QString errorMessage;
    switch (error) {
        case QProcess::FailedToStart:
            errorMessage = "FFmpeg process failed to start. Please ensure FFmpeg is installed and in PATH.";
            break;
        case QProcess::Crashed:
            errorMessage = "FFmpeg process crashed unexpectedly.";
            break;
        case QProcess::Timedout:
            errorMessage = "FFmpeg process timed out.";
            break;
        case QProcess::WriteError:
            errorMessage = "Error writing to FFmpeg process.";
            break;
        case QProcess::ReadError:
            errorMessage = "Error reading from FFmpeg process.";
            break;
        default:
            errorMessage = "Unknown FFmpeg process error.";
            break;
    }
    
    // 发出错误信号
    emit captureError(errorMessage);
    emit outputReady("Error: " + errorMessage);
    
    // 重置录制状态
    m_isCapturing = false;
}

// 处理进程结束
void ScreenCapturer::handleProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    // 重置录制状态
    m_isCapturing = false;
    
    if (exitStatus == QProcess::NormalExit) {
        // 正常退出
        emit captureStopped(m_outputFilePath);
        emit outputReady("Screen capture stopped. File saved as: " + m_outputFilePath);
    } else {
        // 异常退出
        QString errorMessage = QString("FFmpeg exited with error code: %1").arg(exitCode);
        emit captureError(errorMessage);
        emit outputReady("Error: " + errorMessage);
    }
}

// 生成输出文件名
QString ScreenCapturer::generateOutputFileName() const
{
    // 确保videos目录存在
    QDir videosDir("videos");
    if (!videosDir.exists()) {
        videosDir.mkpath(".");
    }
    
    // 生成时间戳文件名
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString fileName = QString("screen_%1.mp4").arg(timestamp);
    
    return videosDir.absoluteFilePath(fileName);
}