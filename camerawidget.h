#ifndef CAMERAWIDGET_H
#define CAMERAWIDGET_H

#include <QWidget>
#include <QCamera>
#include <QCameraViewfinder>
#include <QCameraImageCapture>
#include <QMediaRecorder>
#include <QCameraInfo>
#include <QDateTime>
#include <QDir>


#include <QVBoxLayout>
#include <QTimer>
#include <QThread>

class CameraWidget : public QWidget
{
    Q_OBJECT

public:
    explicit CameraWidget(QWidget *parent = nullptr);
    ~CameraWidget();

    // 公共方法
    void capturePhoto();
    void startRecording();
    void stopRecording();
    bool isRecording() const;
    void toggleCamera();
    bool isCameraActive() const;
    
signals:
    // 信号
    void imageCaptured(int id, const QImage &preview);
    void imageSaved(const QString &fileName);
    void videoSaved(const QString &fileName);
    void cameraError(const QString &errorMessage);
    void recordingStopped(const QString &path);

    void videoRecorded(const QString &path);

private slots:

// 私有槽函数
    void handleImageSaved(int id, const QString &fileName);
    void handleRecorderStateChanged(QMediaRecorder::State state);
    void handleCameraError();
    void handleRecorderError();

private:
    // 私有成员变量
    QCamera *m_camera;
    QCameraViewfinder *m_viewfinder;
    QCameraImageCapture *m_imageCapture;
    QMediaRecorder *m_mediaRecorder;
    QCamera::State m_cameraState;

    bool m_isRecording;



    QString m_currentRecordingFile;  // 当前录制的文件路径
    QTimer* m_recordingTimer; // 用于模拟录制时长
    int m_recordingSeconds;   // 记录已录制的秒数
    QString m_currentVideoPath; // 记录当前要生成的视频文件路径
    
    // 私有方法
    QString generateFileName(const QString &extension) const;
    void setupCamera();
    void setupConnections();
    void logMessage(const QString &message) const;
    void testCameraRecording();
    bool checkApplicationPermissions() const;
    void checkCameraHardwareInfo(const QCameraInfo &cameraInfo);
    void checkCameraDriverCompatibility(const QCameraInfo &cameraInfo);
    void estimateCameraPerformance();
    void onRecordingTimerTimeout();
};

#endif // CAMERAWIDGET_H