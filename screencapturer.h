#ifndef SCREENCAPTURER_H
#define SCREENCAPTURER_H

#include <QObject>
#include <QProcess>
#include <QString>
#include "deviceinfohelper.h"

class ScreenCapturer : public QObject
{
    Q_OBJECT

public:
    explicit ScreenCapturer(QObject *parent = nullptr);
    ~ScreenCapturer();

    // 开始屏幕录制
    void startCapture();
    
    // 停止屏幕录制
    void stopCapture();
    
    // 检查是否正在录制
    bool isCapturing() const;
    
    // 获取录制的文件路径
    QString getOutputFilePath() const;

signals:
    // 录制开始信号
    void captureStarted();
    
    // 录制停止信号
    void captureStopped(QString filePath);
    
    // 录制错误信号
    void captureError(QString errorMessage);
    
    // 输出日志信号
    void outputReady(QString output);

private slots:
    // 处理进程输出
    void handleProcessOutput();
    
    // 处理进程错误
    void handleProcessError(QProcess::ProcessError error);
    
    // 处理进程结束
    void handleProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);

private:
    // 进程对象
    QProcess *m_ffmpegProcess;
    
    // 录制状态
    bool m_isCapturing;
    
    // 输出文件路径
    QString m_outputFilePath;
    
    // 生成输出文件名
    QString generateOutputFileName() const;
};

#endif // SCREENCAPTURER_H