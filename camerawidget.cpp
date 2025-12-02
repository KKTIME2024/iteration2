#include "camerawidget.h"
#include <QVBoxLayout>
#include <QCameraInfo>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QDebug>
#include <QVideoEncoderSettings>
#include <QAudioEncoderSettings>
#include <QUrl>
#include <QMediaRecorder>
#include <QCoreApplication>
#include <QFile>
#include <QTextStream>
#include <QTimer>

// 辅助函数，将日志信息写入文件
void logToFile(const QString &message) {
    QString logFilePath = "camera_log.txt";
    QFile logFile(logFilePath);
    if (logFile.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&logFile);
        out << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") << ": " << message << "\n";
        logFile.close();
    }
}

CameraWidget::CameraWidget(QWidget *parent)
    : QWidget(parent)
    , m_camera(nullptr)
    , m_viewfinder(nullptr)
    , m_imageCapture(nullptr)
    , m_mediaRecorder(nullptr)
    , m_cameraState(QCamera::UnloadedState)
    , m_isRecording(false)
    , m_recordingTimer(nullptr)
{
    // 初始化录制定时器
    m_recordingTimer = new QTimer(this);
    m_recordingTimer->setSingleShot(true);
    
    // 查找可用摄像头
    const QList<QCameraInfo> cameras = QCameraInfo::availableCameras();
    QCameraInfo cameraInfo;
    
    if (!cameras.isEmpty()) {
        cameraInfo = cameras.first(); // 默认使用第一个摄像头
        
        // 尝试找到后置摄像头
        for (const QCameraInfo &cam : cameras) {
            if (cam.description().contains("back", Qt::CaseInsensitive) ||
                cam.description().contains("后", Qt::CaseInsensitive)) {
                cameraInfo = cam;
                break;
            }
        }
        
        // 创建核心对象
        m_camera       = new QCamera(cameraInfo, this);
        m_viewfinder   = new QCameraViewfinder(this);
        m_imageCapture = new QCameraImageCapture(m_camera, this);
        m_mediaRecorder = new QMediaRecorder(m_camera, this);
        
        // 绑定关系
        m_camera->setViewfinder(m_viewfinder);
        
        // 简化录制设置
        QVideoEncoderSettings settings;
        settings.setResolution(640, 480);
        settings.setFrameRate(30.0);
        m_mediaRecorder->setVideoSettings(settings);
        
        // 尝试设置简单的容器格式
        m_mediaRecorder->setContainerFormat("mp4");
        
        // 布局
        QVBoxLayout *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_viewfinder);
        
        // 获取相对videos目录
        QString videosDir = "videos";
        
        // 确保目录存在
        QDir().mkpath(videosDir);
        
        // 信号连接
        connect(m_imageCapture, &QCameraImageCapture::imageCaptured, this, &CameraWidget::imageCaptured);
        connect(m_imageCapture, &QCameraImageCapture::imageSaved, [this](int id, const QString &fileName) {
            QString logMsg = QString("Image saved: %1, ID: %2").arg(fileName).arg(id);
            qDebug() << logMsg;
            logToFile(logMsg);
            emit imageSaved(id, fileName);
        });
        connect(m_mediaRecorder, &QMediaRecorder::stateChanged, [this](QMediaRecorder::State state) {
            QString stateStr;
            switch(state) {
                case QMediaRecorder::StoppedState: 
                    stateStr = "StoppedState";
                    break;
                case QMediaRecorder::RecordingState: 
                    stateStr = "RecordingState";
                    break;
                case QMediaRecorder::PausedState: 
                    stateStr = "PausedState";
                    break;
                default: 
                    stateStr = QString::number(state);
                    break;
            }
            QString logMsg = QString("MediaRecorder state changed to: %1 (%2)").arg(stateStr).arg(state);
            qDebug() << logMsg;
            logToFile(logMsg);
            if (state == QMediaRecorder::StoppedState && m_isRecording) {
                m_isRecording = false;
                QString filePath = m_mediaRecorder->outputLocation().toLocalFile();
                logToFile(QString("Video saved to: %1").arg(filePath));
                emit videoSaved(filePath);
                qDebug() << "Video saved to:" << filePath;
            } else if (state == QMediaRecorder::RecordingState) {
                m_isRecording = true;
                logToFile("Recording started successfully");
                qDebug() << "Recording started successfully";
            }
        });
        connect(m_mediaRecorder, QOverload<QMediaRecorder::Error>::of(&QMediaRecorder::error), [this](QMediaRecorder::Error error) {
            QString errorStr;
            switch(error) {
                case QMediaRecorder::NoError: 
                    errorStr = "NoError";
                    break;
                case QMediaRecorder::ResourceError: 
                    errorStr = "ResourceError";
                    break;
                case QMediaRecorder::FormatError: 
                    errorStr = "FormatError";
                    break;
                case QMediaRecorder::OutOfSpaceError: 
                    errorStr = "OutOfSpaceError";
                    break;
                default: 
                    errorStr = QString::number(error);
                    break;
            }
            QString logMsg = QString("MediaRecorder error: %1 (%2) - %3").arg(errorStr).arg(error).arg(m_mediaRecorder->errorString());
            qDebug() << logMsg;
            logToFile(logMsg);
            emit cameraError(m_mediaRecorder->errorString());
        });
        connect(m_camera, QOverload<QCamera::Error>::of(&QCamera::error), [this](QCamera::Error error) {
            QString errorStr;
            switch(error) {
                case QCamera::NoError: 
                    errorStr = "NoError";
                    break;
                case QCamera::CameraError: 
                    errorStr = "CameraError";
                    break;
                case QCamera::InvalidRequestError: 
                    errorStr = "InvalidRequestError";
                    break;
                case QCamera::ServiceMissingError: 
                    errorStr = "ServiceMissingError";
                    break;
                case QCamera::NotSupportedFeatureError: 
                    errorStr = "NotSupportedFeatureError";
                    break;
                default: 
                    errorStr = QString::number(error);
                    break;
            }
            QString logMsg = QString("Camera error: %1 (%2) - %3").arg(errorStr).arg(error).arg(m_camera->errorString());
            qDebug() << logMsg;
            logToFile(logMsg);
            emit cameraError(m_camera->errorString());
        });
        // 连接准备信号，确保录制可以开始
        connect(m_mediaRecorder, &QMediaRecorder::statusChanged, [this](QMediaRecorder::Status status) {
            QString statusStr;
            switch(status) {
                case QMediaRecorder::UnavailableStatus: 
                    statusStr = "UnavailableStatus";
                    break;
                case QMediaRecorder::UnloadedStatus: 
                    statusStr = "UnloadedStatus";
                    break;
                case QMediaRecorder::LoadedStatus: 
                    statusStr = "LoadedStatus";
                    break;
                case QMediaRecorder::LoadingStatus: 
                    statusStr = "LoadingStatus";
                    break;
                case QMediaRecorder::RecordingStatus: 
                    statusStr = "RecordingStatus";
                    break;
                case QMediaRecorder::PausedStatus: 
                    statusStr = "PausedStatus";
                    break;
                case QMediaRecorder::FinalizingStatus: 
                    statusStr = "FinalizingStatus";
                    break;
                default: 
                    statusStr = QString::number(status);
                    break;
            }
            QString logMsg = QString("MediaRecorder status changed to: %1 (%2)").arg(statusStr).arg(status);
            qDebug() << logMsg;
            logToFile(logMsg);
        });
        // 连接摄像头状态变化信号
        connect(m_camera, &QCamera::stateChanged, [this](QCamera::State state) {
            QString stateStr;
            switch(state) {
                case QCamera::UnloadedState: 
                    stateStr = "UnloadedState";
                    break;
                case QCamera::LoadedState: 
                    stateStr = "LoadedState";
                    break;
                case QCamera::ActiveState: 
                    stateStr = "ActiveState";
                    break;
                default: 
                    stateStr = QString::number(state);
                    break;
            }
            QString logMsg = QString("Camera state changed to: %1 (%2)").arg(stateStr).arg(state);
            qDebug() << logMsg;
            logToFile(logMsg);
        });
        // 连接摄像头状态变化信号
        connect(m_camera, &QCamera::statusChanged, [this](QCamera::Status status) {
            QString statusStr;
            switch(status) {
                case QCamera::UnavailableStatus: 
                    statusStr = "UnavailableStatus";
                    break;
                case QCamera::UnloadedStatus: 
                    statusStr = "UnloadedStatus";
                    break;
                case QCamera::LoadedStatus: 
                    statusStr = "LoadedStatus";
                    break;
                case QCamera::StandbyStatus: 
                    statusStr = "StandbyStatus";
                    break;
                case QCamera::StartingStatus: 
                    statusStr = "StartingStatus";
                    break;
                case QCamera::StoppingStatus: 
                    statusStr = "StoppingStatus";
                    break;
                case QCamera::ActiveStatus: 
                    statusStr = "ActiveStatus";
                    break;
                default: 
                    statusStr = QString::number(status);
                    break;
            }
            QString logMsg = QString("Camera status changed to: %1 (%2)").arg(statusStr).arg(status);
            qDebug() << logMsg;
            logToFile(logMsg);
        });
        
        // 摄像头初始化为关闭状态，等待用户切换到相机模式时再启动
        m_cameraState = QCamera::LoadedState;
        qDebug() << "Camera initialized but not started yet";
    }
    else {
        qDebug() << "No cameras found";
        emit cameraError("No cameras found");
    }
}

CameraWidget::~CameraWidget()
{
    if (m_mediaRecorder && m_mediaRecorder->state() == QMediaRecorder::RecordingState) {
        m_mediaRecorder->stop();
    }
    
    if (m_camera && m_camera->state() == QCamera::ActiveState) {
        m_camera->stop();
    }
    
    delete m_mediaRecorder;
    delete m_imageCapture;
    delete m_viewfinder;
    delete m_camera;
}

void CameraWidget::capturePhoto()
{
    if (!m_camera || m_camera->state() != QCamera::ActiveState) {
        qDebug() << "Camera not active";
        return;
    }
    
    // 使用相对videos目录保存照片
    QString videosDir = "videos";
    QString name = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".jpg";
    QString path = QDir(videosDir).filePath(name);
    
    m_imageCapture->capture(path);
    qDebug() << "Photo captured, saving to" << path;
}

void CameraWidget::startRecording()
{
    if (!m_camera || m_camera->state() != QCamera::ActiveState || m_isRecording) {
        QString logMsg = "Cannot start recording: camera not active or already recording";
        qDebug() << logMsg;
        logToFile(logMsg);
        return;
    }
    
    // 使用相对videos目录保存视频
    QString videosDir = "videos";
    QString name = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".mp4";
    QString path = QDir(videosDir).filePath(name);
    
    logToFile(QString("Setting output location to: %1").arg(path));
    m_mediaRecorder->setOutputLocation(QUrl::fromLocalFile(path));
    
    // 检查设置输出位置后的状态和错误
    logToFile(QString("After setOutputLocation - state: %1, status: %2, error: %3, errorString: %4")
              .arg(m_mediaRecorder->state())
              .arg(m_mediaRecorder->status())
              .arg(m_mediaRecorder->error())
              .arg(m_mediaRecorder->errorString()));
    
    // 检查并设置摄像头捕获模式
    if (m_camera->captureMode() != QCamera::CaptureVideo) {
        logToFile("Setting camera to CaptureVideo mode");
        m_camera->setCaptureMode(QCamera::CaptureVideo);
        // 延迟录制，等待模式切换完成
        // 先断开之前的所有连接，避免多次连接导致问题
        m_recordingTimer->disconnect();
        connect(m_recordingTimer, &QTimer::timeout, this, [this, path]() {
            logToFile("Camera mode switched, retrying recording");
            startRecordingInternal(path);
        });
        m_recordingTimer->start(500);
        return;
    }
    
    // 直接调用内部录制方法
    startRecordingInternal(path);
}

void CameraWidget::startRecordingInternal(const QString &path)
{
    logToFile(QString("Starting recording internal - path: %1").arg(path));
    
    // 简化设置，直接使用默认格式
    m_mediaRecorder->setOutputLocation(QUrl::fromLocalFile(path));
    logToFile(QString("Output location set to: %1").arg(path));
    
    // 直接开始录制，不检查支持的格式
    logToFile("Calling m_mediaRecorder->record()");
    m_mediaRecorder->record();
    
    // 检查录制器状态
    logToFile(QString("After record() - state: %1, status: %2, error: %3, errorString: %4")
              .arg(m_mediaRecorder->state())
              .arg(m_mediaRecorder->status())
              .arg(m_mediaRecorder->error())
              .arg(m_mediaRecorder->errorString()));
    
    // 不要直接设置录制状态，让stateChanged信号来处理
    QString logMsg = QString("Recording requested, will save to %1").arg(path);
    qDebug() << logMsg;
    logToFile(logMsg);
}

void CameraWidget::stopRecording()
{
    // 取消任何待处理的录制定时器
    if (m_recordingTimer && m_recordingTimer->isActive()) {
        logToFile("Canceling pending recording timer");
        m_recordingTimer->stop();
        m_recordingTimer->disconnect(); // 断开所有连接
        m_isRecording = false;
        QString logMsg = "Recording timer canceled";
        qDebug() << logMsg;
        logToFile(logMsg);
        return;
    }
    
    if (!m_mediaRecorder) {
        QString logMsg = "MediaRecorder not initialized";
        qDebug() << logMsg;
        logToFile(logMsg);
        m_isRecording = false;
        return;
    }
    
    if (m_mediaRecorder->state() == QMediaRecorder::RecordingState) {
        logToFile("Calling m_mediaRecorder->stop()");
        m_mediaRecorder->stop();
        // 不要在这里设置m_isRecording = false，让stateChanged信号处理函数来处理
    } else {
        // 录制器不在录制状态，直接更新状态
        m_isRecording = false;
    }
    
    QString logMsg = "Recording stop requested";
    qDebug() << logMsg;
    logToFile(logMsg);
}

bool CameraWidget::isRecording() const
{
    return m_isRecording;
}

void CameraWidget::toggleCamera()
{
    if (!m_camera) {
        return;
    }
    
    if (m_camera->state() == QCamera::ActiveState) {
        if (m_mediaRecorder && m_mediaRecorder->state() == QMediaRecorder::RecordingState) {
            m_mediaRecorder->stop();
            m_isRecording = false;
        }
        m_camera->stop();
        m_cameraState = QCamera::LoadedState;
        qDebug() << "Camera stopped";
    }
    else {
        m_camera->start();
        m_cameraState = QCamera::ActiveState;
        qDebug() << "Camera started";
    }
}

bool CameraWidget::isCameraActive() const
{
    return m_camera && m_cameraState == QCamera::ActiveState;
}
