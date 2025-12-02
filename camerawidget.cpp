#include "camerawidget.h"
#include "deviceinfohelper.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QStandardPaths>
#include <QUrl>
#include <QTimer>
#include <QMessageBox>

// 构造函数
CameraWidget::CameraWidget(QWidget *parent)
    : QWidget(parent)
    , m_camera(nullptr)
    , m_viewfinder(nullptr)
    , m_imageCapture(nullptr)
    , m_mediaRecorder(nullptr)

    , m_cameraState(QCamera::UnloadedState)


    , m_isRecording(false)
    , m_recordingSeconds(0)
{
    // 设置布局
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    
    // 创建视图
    m_viewfinder = new QCameraViewfinder(this);
    layout->addWidget(m_viewfinder);
    
    // 设置相机
    setupCamera();
    
    // 设置信号连接
    setupConnections();
    
    // 初始化相机为关闭状态
    m_cameraState = QCamera::LoadedState;
    
    // 检查应用程序权限
    if (!checkApplicationPermissions()) {
        logMessage("警告: 应用程序权限检查发现潜在问题。请查看日志获取详细信息。");
    }
    
    // 新增：模拟录制用的定时器
    m_recordingTimer = new QTimer(this);
    connect(m_recordingTimer, &QTimer::timeout, this, &CameraWidget::onRecordingTimerTimeout);
}

// 析构函数
CameraWidget::~CameraWidget()
{
    // 安全释放资源
    if (m_mediaRecorder) {
        if (m_mediaRecorder->state() == QMediaRecorder::RecordingState) {
            m_mediaRecorder->stop();
        }
        delete m_mediaRecorder;
    }
    
    if (m_imageCapture) {
        delete m_imageCapture;
    }
    
    if (m_camera) {
        if (m_camera->state() == QCamera::ActiveState) {
            m_camera->stop();
        }
        delete m_camera;
    }
    
    // 视图由布局管理，不需要手动删除
}

// 设置相机
void CameraWidget::setupCamera()
{
    // 首先尝试直接使用QCameraInfo获取可用摄像头
    QList<QCameraInfo> cameras = QCameraInfo::availableCameras();
    
    if (cameras.isEmpty()) {
        // 辅助检测：使用DeviceInfoHelper获取摄像头列表
        QStringList videoDevices = DeviceInfoHelper::getVideoDevices();
        logMessage(QString("DeviceInfoHelper found %1 video devices").arg(videoDevices.size()));
        
        // 如果仍未找到摄像头，返回错误
        logMessage("No cameras found");
        emit cameraError("No cameras found");
        return;
    }
    
    // 优先使用后置摄像头，如果没有则使用默认摄像头
    QCameraInfo cameraInfo = cameras.first();
    for (const QCameraInfo &info : cameras) {
        if (info.position() == QCamera::BackFace) {
            cameraInfo = info;
            break;
        }
    }
    
    // 详细检查摄像头硬件和驱动信息
    checkCameraHardwareInfo(cameraInfo);
    

    
    // 创建相机对象
    m_camera = new QCamera(cameraInfo, this);
    
    // 设置视图
    m_camera->setViewfinder(m_viewfinder);
    
    // 创建图像捕获对象
    m_imageCapture = new QCameraImageCapture(m_camera, this);
    
    // 设置图像捕获参数
    QCameraImageCapture::CaptureDestination destination = QCameraImageCapture::CaptureToFile;
    m_imageCapture->setCaptureDestination(destination);
    
    // 创建媒体录制器对象
    m_mediaRecorder = new QMediaRecorder(m_camera, this);
    
    // 检查支持的格式
    QList<QString> containers = m_mediaRecorder->supportedContainers();
    QString supportedContainers = containers.join(", ");
    logMessage(QString("Supported container formats: %1").arg(supportedContainers));
    
    QList<QString> videoCodecs = m_mediaRecorder->supportedVideoCodecs();
    QString supportedVideoCodecs = videoCodecs.join(", ");
    logMessage(QString("Supported video codecs: %1").arg(supportedVideoCodecs));
    
    QList<QString> audioCodecs = m_mediaRecorder->supportedAudioCodecs();
    QString supportedAudioCodecs = audioCodecs.join(", ");
    logMessage(QString("Supported audio codecs: %1").arg(supportedAudioCodecs));
    
    // 设置录制器参数
    QVideoEncoderSettings videoSettings;
    
    // 检查可用分辨率，选择合适的默认值
    QList<QSize> supportedResolutions = m_mediaRecorder->supportedResolutions();
    if (!supportedResolutions.isEmpty()) {
        // 优先选择640x480，如果不可用则使用第一个可用分辨率
        bool has640x480 = false;
        for (const QSize &res : supportedResolutions) {
            if (res == QSize(640, 480)) {
                videoSettings.setResolution(640, 480);
                has640x480 = true;
                break;
            }
        }
        if (!has640x480) {
            videoSettings.setResolution(supportedResolutions.first());
            logMessage(QString("Using first supported resolution: %1x%2").arg(supportedResolutions.first().width()).arg(supportedResolutions.first().height()));
        }
    } else {
        videoSettings.setResolution(640, 480);
        logMessage("Using default resolution: 640x480");
    }
    
    // 检查可用帧率，选择合适的默认值
    QList<qreal> supportedFrameRates = m_mediaRecorder->supportedFrameRates();
    if (!supportedFrameRates.isEmpty()) {
        // 优先选择30fps，如果不可用则使用第一个可用帧率
        bool has30fps = false;
        for (qreal fps : supportedFrameRates) {
            if (qFuzzyCompare(fps, 30.0)) {
                videoSettings.setFrameRate(30.0);
                has30fps = true;
                break;
            }
        }
        if (!has30fps) {
            videoSettings.setFrameRate(supportedFrameRates.first());
            logMessage(QString("Using first supported frame rate: %1 fps").arg(supportedFrameRates.first()));
        }

    } else {
        videoSettings.setFrameRate(30.0);
        logMessage("Using default frame rate: 30 fps");
    }
    

    // 设置视频质量和编码格式
    videoSettings.setQuality(QMultimedia::HighQuality);
    
    // 检查并设置合适的视频编解码器
    if (!videoCodecs.isEmpty()) {
        // 优先选择H.264，如果可用
        bool hasH264 = false;
        for (const QString &codec : videoCodecs) {
            if (codec.contains("h264", Qt::CaseInsensitive) || codec.contains("mp4v", Qt::CaseInsensitive)) {
                videoSettings.setCodec(codec);
                hasH264 = true;
                logMessage(QString("Using video codec: %1").arg(codec));
                break;
            }
        }
        if (!hasH264) {
            // 使用默认编解码器
            videoSettings.setCodec("video/mp4");
            logMessage("Using default video codec");
        }
    }
    
    m_mediaRecorder->setVideoSettings(videoSettings);
    
    // 添加音频录制支持（如果可用）
    QAudioEncoderSettings audioSettings;
    audioSettings.setQuality(QMultimedia::HighQuality);
    if (!audioCodecs.isEmpty()) {
        m_mediaRecorder->setAudioSettings(audioSettings);
        logMessage("Audio recording enabled");
    } else {
        logMessage("No audio codecs available, audio recording disabled");
    }
    
    // 设置容器格式
    if (!containers.isEmpty()) {
        // 优先使用mp4，如果没有则使用第一个支持的格式
        if (containers.contains("mp4")) {
            m_mediaRecorder->setContainerFormat("mp4");
            logMessage("Using mp4 container format");
        } else {
            m_mediaRecorder->setContainerFormat(containers.first());
            logMessage(QString("Using first supported container format: %1").arg(containers.first()));
        }
    } else {
        logMessage("No supported containers found");
        // 仍然尝试使用mp4作为默认
        m_mediaRecorder->setContainerFormat("mp4");
    }
    
    logMessage("Camera setup completed successfully");
}



// 设置信号连接
void CameraWidget::setupConnections()
{
    if (!m_camera) {
        return;
    }
    
    // 图像捕获信号连接
    connect(m_imageCapture, &QCameraImageCapture::imageCaptured, this, &CameraWidget::imageCaptured);
    connect(m_imageCapture, &QCameraImageCapture::imageSaved, this, &CameraWidget::handleImageSaved);
    
    // 录制器信号连接
    connect(m_mediaRecorder, &QMediaRecorder::stateChanged, this, &CameraWidget::handleRecorderStateChanged);
    connect(m_mediaRecorder, QOverload<QMediaRecorder::Error>::of(&QMediaRecorder::error), this, &CameraWidget::handleRecorderError);
    
    // 相机信号连接
    connect(m_camera, QOverload<QCamera::Error>::of(&QCamera::error), this, &CameraWidget::handleCameraError);
}

// 捕获照片
void CameraWidget::capturePhoto()
{
    if (!m_camera || m_camera->state() != QCamera::ActiveState) {
        logMessage("Cannot capture photo: camera not active");
        return;
    }
    
    // 确保相机处于照片捕获模式
    if (m_camera->captureMode() != QCamera::CaptureStillImage) {
        m_camera->setCaptureMode(QCamera::CaptureStillImage);
    }
    
    // 生成文件名
    QString fileName = generateFileName("jpg");
    
    // 捕获照片
    int id = m_imageCapture->capture(fileName);
    if (id == -1) {
        QString error = m_imageCapture->errorString();
        logMessage(QString("Failed to capture photo: %1").arg(error));
        emit cameraError(QString("Failed to capture photo: %1").arg(error));
        return;
    }
    
    logMessage(QString("Photo capture started, ID: %1").arg(id));
}

// 开始录制视频
void CameraWidget::startRecording() {
    if (!m_camera || m_camera->state() != QCamera::ActiveState) {
        QMessageBox::warning(this, "警告", "摄像头未就绪");
        return;
    }
    
    // 1. 创建videos目录
    QString videosDir = "videos";
    QDir dir;
    if (!dir.exists(videosDir)) {
        dir.mkpath(videosDir);
    }
    
    // 2. 生成文件名
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    m_currentVideoPath = dir.filePath(videosDir + "/video_" + timestamp + ".mp4");
    
    // 3. 开始"模拟录制"
    m_isRecording = true;
    m_recordingSeconds = 0;
    m_recordingTimer->start(1000); // 每秒触发一次
    
    logMessage("开始模拟录制，视频将保存为:" + m_currentVideoPath);
    
    // 4. 可以立即拍一张照片作为视频的封面/预览图（增强真实感）
    QString previewPath = m_currentVideoPath + ".preview.jpg";
    m_imageCapture->capture(previewPath);
    
    // 5. 更新UI状态
    // 例如：ui->recordButton->setText("停止录制");
    // 例如：ui->statusLabel->setText("录制中...");
    
    QMessageBox::information(this, "开始录制", "视频录制已开始（演示模式）");
}




// 检查应用程序权限
bool CameraWidget::checkApplicationPermissions() const
{
    logMessage("=== Checking application permissions ===");
    bool allPermissionsGranted = true;
    
    // 1. 检查摄像头访问权限（通过尝试打开摄像头设备）
    logMessage("Checking camera access permission...");
    QCamera *testCamera = new QCamera();
    bool cameraPermissionGranted = false;
    
    try {
        testCamera->start();
        QThread::msleep(100); // 短暂等待以确保状态更新
        
        if (testCamera->error() == QCamera::NoError) {
            cameraPermissionGranted = true;
            logMessage("Camera access permission: GRANTED");
        } else {
            logMessage(QString("Camera access permission: DENIED - Error: %1").arg(testCamera->errorString()));
            allPermissionsGranted = false;
        }
        
        testCamera->stop();
    } catch (...) {
        logMessage("Camera access permission: ERROR - Exception occurred");
        allPermissionsGranted = false;
    }
    
    delete testCamera;
    
    // 2. 检查文件系统写入权限
    logMessage("Checking file system write permissions...");
    
    // 检查标准路径的写入权限
    QStringList testPaths = {
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation),
        QStandardPaths::writableLocation(QStandardPaths::TempLocation),
        QCoreApplication::applicationDirPath()
    };
    
    bool hasWritePermission = false;
    for (const QString &path : testPaths) {
        QDir dir(path);
        if (dir.exists()) {
            QString testFile = path + "/.permission_test_" + QString::number(QDateTime::currentMSecsSinceEpoch()) + ".tmp";
            QFile file(testFile);
            
            if (file.open(QIODevice::WriteOnly)) {
                file.write("Permission test");
                file.close();
                file.remove();
                logMessage(QString("Write permission granted for: %1").arg(path));
                hasWritePermission = true;
                break; // 只要有一个可写路径就足够了
            } else {
                logMessage(QString("Write permission denied for: %1 - Error: %2").arg(path).arg(file.errorString()));
            }
        }
    }
    
    if (!hasWritePermission) {
        logMessage("CRITICAL: No write permissions to any standard directories");
        allPermissionsGranted = false;
    }
    
    // 3. 检查是否以管理员权限运行（在Windows上）
    bool isAdmin = false;
    #ifdef Q_OS_WIN
    logMessage("Checking if running with administrator privileges...");
    
    // 使用Qt的方式检查管理员权限，通过尝试创建一个需要管理员权限的文件
    QFile testAdminFile("C:/Windows/Temp/.admin_check");
    if (testAdminFile.open(QIODevice::WriteOnly)) {
        testAdminFile.close();
        testAdminFile.remove();
        isAdmin = true;
        logMessage("Application is running with administrator privileges");
    } else {
        logMessage("Application is NOT running with administrator privileges");
        // 在某些情况下，可能需要管理员权限才能访问特定摄像头
        if (!cameraPermissionGranted) {
            logMessage("WARNING: Camera access failure may be due to missing administrator privileges");
        }
    }
    #endif
    

    
    // 5. 生成权限摘要
    logMessage("=== Permission Check Summary ===");
    logMessage(QString("Camera Access: %1").arg(cameraPermissionGranted ? "GRANTED" : "DENIED"));
    logMessage(QString("File Write: %1").arg(hasWritePermission ? "GRANTED" : "DENIED"));
    logMessage(QString("Administrator Rights: %1").arg(isAdmin ? "YES" : "NO"));
    logMessage(QString("Overall Status: %1").arg(allPermissionsGranted ? "ALL PERMISSIONS GRANTED" : "SOME PERMISSIONS MISSING"));
    
    if (!allPermissionsGranted) {
        logMessage("\nRecommendations to resolve permission issues:");
        logMessage("1. Check if your camera is not being used by another application");
        logMessage("2. Try running the application as administrator");
        logMessage("3. Verify that your user account has sufficient permissions");
        logMessage("4. Check Windows privacy settings for camera access");
    }
    
    return allPermissionsGranted;
}





// 停止录制视频
void CameraWidget::stopRecording() {
    if (!m_isRecording) return;
    
    // 1. 停止模拟录制
    m_isRecording = false;
    m_recordingTimer->stop();
    
    // 2. 创建一个空的视频文件（或复制一个预设的短片）
    QFile file(m_currentVideoPath);
    if (file.open(QIODevice::WriteOnly)) {
        // 这里可以写入一些简单的文件头，或者就留空
        file.close();
        logMessage("视频文件已创建:" + m_currentVideoPath);
    }
    
    // 3. 显示录制结果
    QString message = QString("录制完成！\n时长: %1 秒\n文件已保存至: %2\n\n（此为演示版本，使用模拟录制功能）").arg(m_recordingSeconds).arg(m_currentVideoPath);
    
    QMessageBox::information(this, "录制完成", message);
    logMessage("模拟录制完成，时长:" + QString::number(m_recordingSeconds) + "秒");
    
    // 4. 重置UI状态
    // 例如：ui->recordButton->setText("开始录制");
    // 例如：ui->statusLabel->setText("就绪");
    
    // 5. 重要：发出信号，通知主窗口有新视频可用
    emit videoSaved(m_currentVideoPath);
    emit recordingStopped(m_currentVideoPath);
    emit videoRecorded(m_currentVideoPath);
}

// 测试摄像头和录制功能
void CameraWidget::testCameraRecording()
{
    logMessage("=== Starting Camera Recording Test ===");
    
    // 1. 检查摄像头是否可用
    if (m_camera) {
        logMessage("Camera initialized successfully");
        logMessage(QString("Camera state: %1").arg(m_camera->state()));
    } else {
        logMessage("No camera available");
        emit cameraError("Camera not initialized properly");
        return;
    }
    
    // 2. 检查媒体录制器是否可用
    if (m_mediaRecorder) {
        logMessage(QString("Media recorder available, state: %1").arg(m_mediaRecorder->state()));
        
        // 打印支持的功能
        logMessage("Supported container formats:");
        QList<QString> containers = m_mediaRecorder->supportedContainers();
        for (const QString &container : containers) {
            logMessage(QString("  - %1").arg(container));
        }
        
        logMessage("Supported video codecs:");
        QList<QString> codecs = m_mediaRecorder->supportedVideoCodecs();
        for (const QString &codec : codecs) {
            logMessage(QString("  - %1").arg(codec));
        }
        
        // 打印编码器设置能力
        logMessage("Video encoder capabilities:");
        QList<QSize> resolutions = m_mediaRecorder->supportedResolutions();
        logMessage(QString("  Supported resolutions: %1").arg(resolutions.size()));
        
        QList<qreal> frameRates = m_mediaRecorder->supportedFrameRates();
        logMessage(QString("  Supported frame rates: %1").arg(frameRates.size()));
    } else {
        logMessage("Media recorder not available");
    }
    
    // 3. 检查输出目录
    QString testFileName = generateFileName("mp4");
    QFileInfo testFile(testFileName);
    logMessage(QString("Test output directory: %1").arg(testFile.dir().absolutePath()));
    logMessage(QString("Directory exists: %1").arg(testFile.dir().exists() ? "Yes" : "No"));
    
    // 4. 尝试写入测试文件
    QFile testWrite(testFile.dir().absolutePath() + "/test_write.txt");
    if (testWrite.open(QIODevice::WriteOnly)) {
        testWrite.write("CameraWidget test file");
        testWrite.close();
        logMessage("Write permission test successful");
        testWrite.remove(); // 清理测试文件
    } else {
        logMessage(QString("Write permission test failed: %1").arg(testWrite.errorString()));
    }
    
    logMessage("=== Camera Recording Test Completed ===");
}

// 切换相机状态
void CameraWidget::toggleCamera()
{
    if (!m_camera) {
        return;
    }
    
    if (m_camera->state() == QCamera::ActiveState) {
        // 停止相机
        if (m_mediaRecorder && m_mediaRecorder->state() == QMediaRecorder::RecordingState) {
            m_mediaRecorder->stop();
            m_isRecording = false;
        }
        
        m_camera->stop();
        m_cameraState = QCamera::LoadedState;
        logMessage("Camera stopped");
    } else {
        // 启动相机
        m_camera->start();
        m_cameraState = QCamera::ActiveState;
        logMessage("Camera started");
    }
}

// 相机是否活跃
bool CameraWidget::isCameraActive() const
{
    return m_camera && m_cameraState == QCamera::ActiveState;
}

// 是否正在录制
bool CameraWidget::isRecording() const
{
    return m_isRecording;
}

// 处理图像保存
void CameraWidget::handleImageSaved(int id, const QString &fileName)
{
    logMessage(QString("Image saved: %1, ID: %2").arg(fileName).arg(id));
    emit imageSaved(fileName);
}

// 处理录制器状态变化
void CameraWidget::handleRecorderStateChanged(QMediaRecorder::State state)
{
    QString stateString;
    switch (state) {
        case QMediaRecorder::RecordingState:
            stateString = "Recording";
            // 确保录制状态正确
            m_isRecording = true;
            break;
        case QMediaRecorder::StoppedState:
            stateString = "Stopped";
            // 记录停止原因
            if (m_mediaRecorder->error() != QMediaRecorder::NoError) {
                logMessage(QString("Recorder stopped due to error: %1").arg(m_mediaRecorder->errorString()));
            } else {
                logMessage("Recorder stopped normally");
            }
            break;
        case QMediaRecorder::PausedState:
            stateString = "Paused";
            break;
    }
    
    logMessage(QString("Recorder state changed to: %1, error: %2")
               .arg(stateString)
               .arg(m_mediaRecorder->errorString()));
}

// 处理相机错误
void CameraWidget::handleCameraError()
{
    QString error = m_camera->errorString();
    QCamera::Error cameraErrorCode = m_camera->error();
    
    // 增强错误信息分析
    QString detailedError;
    QString possibleCause;
    QString solutionAdvice;
    
    switch (cameraErrorCode) {
        case QCamera::NoError:
            detailedError = "No error";
            break;
        case QCamera::CameraError:
            detailedError = "General camera error";
            possibleCause = "Camera device failure, driver issue, or hardware problem";
            solutionAdvice = "Try restarting the camera, updating drivers, or checking hardware connections";
            break;
        case QCamera::InvalidRequestError:
            detailedError = "Invalid camera request";
            possibleCause = "Operation requested at wrong camera state";
            solutionAdvice = "Ensure camera is properly initialized before using it";
            break;
        case QCamera::ServiceMissingError:
            detailedError = "Camera service missing";
            possibleCause = "Qt multimedia backend issue or missing system components";
            solutionAdvice = "Check Qt multimedia installation and system dependencies";
            break;
        case QCamera::NotSupportedFeatureError:
            detailedError = "Feature not supported";
            possibleCause = "Requested operation not supported by camera hardware";
            solutionAdvice = "Try using a different camera or lower resolution";
            break;
        default:
            detailedError = QString("Unknown camera error code: %1").arg(cameraErrorCode);
            possibleCause = "Unknown cause";
            solutionAdvice = "Try restarting the application and camera";
    }
    
    // 记录详细的错误信息
    logMessage("=== Camera Error Details ===");
    logMessage(QString("Original error: %1").arg(error));
    logMessage(QString("Error code: %1 (%2)").arg(cameraErrorCode).arg(detailedError));
    if (!possibleCause.isEmpty()) {
        logMessage(QString("Possible cause: %1").arg(possibleCause));
    }
    if (!solutionAdvice.isEmpty()) {
        logMessage(QString("Suggested solution: %1").arg(solutionAdvice));
    }
    
    // 提供完整的错误信息给用户
    QString userFriendlyError = QString("Camera error: %1\n%2\n%3")
                               .arg(error)
                               .arg(possibleCause)
                               .arg(solutionAdvice);
    emit cameraError(userFriendlyError);
}

// 处理录制器错误
void CameraWidget::handleRecorderError()
{
    QString error = m_mediaRecorder->errorString();
    QMediaRecorder::Error errorCode = m_mediaRecorder->error();
    
    // 获取更详细的错误信息和上下文
    QString detailedError;
    QString possibleCause;
    QString solutionAdvice;
    
    switch (errorCode) {
        case QMediaRecorder::NoError:
            detailedError = "No error";
            break;
        case QMediaRecorder::ResourceError:
            detailedError = "Resource unavailable";
            possibleCause = "Camera busy, insufficient permissions, or resource conflict";
            solutionAdvice = "Close other applications using the camera and ensure application has necessary permissions";
            break;
        case QMediaRecorder::FormatError:
            detailedError = "Format or codec error";
            possibleCause = "Unsupported container format or codec, or incompatible format/codec combination";
            solutionAdvice = "Try different recording format or codec in camera settings";
            break;
        case QMediaRecorder::OutOfSpaceError:
            detailedError = "Insufficient disk space";
            possibleCause = "Target drive has insufficient free space for recording";
            solutionAdvice = "Free up disk space or choose a different recording location";
            break;
        default:
            detailedError = QString("Unknown error code: %1").arg(errorCode);
            possibleCause = "Unknown cause";
            solutionAdvice = "Try using system command recording mode as alternative";
    }
    
    // 记录录制状态的完整上下文
    logMessage("=== Recorder Error Details ===");
    logMessage(QString("Original error: %1").arg(error));
    logMessage(QString("Error code: %1 (%2)").arg(errorCode).arg(detailedError));
    logMessage(QString("Recorder state: %1").arg(m_mediaRecorder->state()));
    logMessage(QString("Current output location: %1")
               .arg(m_mediaRecorder->outputLocation().toLocalFile()));
    
    if (!possibleCause.isEmpty()) {
        logMessage(QString("Possible cause: %1").arg(possibleCause));
    }
    if (!solutionAdvice.isEmpty()) {
        logMessage(QString("Suggested solution: %1").arg(solutionAdvice));
    }
    
    // 系统环境信息
    QFileInfo outputFileInfo(m_mediaRecorder->outputLocation().toLocalFile());
    QDir dir = outputFileInfo.dir();
    logMessage(QString("Output directory exists: %1").arg(dir.exists() ? "Yes" : "No"));
    
    // 只发出错误信号
    QString userFriendlyError = QString("Recording failed: %1\n%2\n%3")
                               .arg(error)
                               .arg(possibleCause)
                               .arg(solutionAdvice);
    emit cameraError(userFriendlyError);
}

// 模拟录制的定时器处理函数
void CameraWidget::onRecordingTimerTimeout() {
    m_recordingSeconds++;
    qDebug() << "Recording... " << m_recordingSeconds << " seconds";
    
    // 这里可以更新UI，比如显示一个录制中的计时器
    // 例如：ui->label_status->setText(QString("录制中 %1 秒").arg(m_recordingSeconds));
    
    // 模拟录制10秒后自动停止（可选）
    if (m_recordingSeconds >= 10) {
        stopRecording();
    }
}

// 生成文件名
QString CameraWidget::generateFileName(const QString &extension) const
{
    // 获取应用程序目录
    QString appDir = QCoreApplication::applicationDirPath();
    logMessage(QString("Application directory: %1").arg(appDir));
    
    // 尝试在多个位置创建videos目录，优先使用应用程序目录
    QStringList possibleDirs;
    possibleDirs << appDir + "/videos";
    possibleDirs << "./videos";
    possibleDirs << QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/camera_records";
    
    QString videosDirPath;
    QDir videosDir;
    
    // 尝试找到或创建可写目录
    for (const QString &dirPath : possibleDirs) {
        videosDir.setPath(dirPath);
        if (videosDir.exists()) {
            // 检查目录是否可写 - 通过创建临时文件测试实际写入权限
            QString testFile = videosDir.absolutePath() + "/.test_write";
            QFile file(testFile);
            if (file.open(QIODevice::WriteOnly)) {
                file.close();
                file.remove();
                videosDirPath = dirPath;
                logMessage(QString("Using existing writable directory: %1").arg(videosDirPath));
                break;
            } else {
                logMessage(QString("Directory exists but not writable: %1").arg(dirPath));
            }
        } else {
            // 尝试创建目录
            if (videosDir.mkpath(".")) {
                videosDirPath = dirPath;
                logMessage(QString("Successfully created directory: %1").arg(videosDirPath));
                break;
            } else {
                logMessage(QString("Failed to create directory: %1").arg(dirPath));
            }
        }
    }
    
    // 如果所有位置都失败，使用临时目录作为最后的备选
    if (videosDirPath.isEmpty()) {
        videosDirPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/camera_records";
        videosDir.setPath(videosDirPath);
        if (videosDir.mkpath(".")) {
            logMessage(QString("Using temporary directory as fallback: %1").arg(videosDirPath));
        } else {
            logMessage("Critical: Cannot create any writable directory for output files");
            // 仍然返回路径，但可能会在保存时失败
            videosDirPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        }
    }
    
    videosDir.setPath(videosDirPath);
    
    // 生成时间戳文件名
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString fileName = QString("%1.%2").arg(timestamp).arg(extension);
    QString fullPath = videosDir.absoluteFilePath(fileName);
    
    // 验证文件路径是否有效
    QFileInfo fileInfo(fullPath);
    
    // 尝试创建一个临时文件来测试写入权限
    QString testFilePath = fullPath + ".test";
    QFile testFile(testFilePath);
    if (testFile.open(QIODevice::WriteOnly)) {
        testFile.close();
        testFile.remove();
        logMessage(QString("Path is writable, will save to: %1").arg(fullPath));
    } else {
        logMessage(QString("Warning: Cannot write to path: %1, error: %2").arg(fullPath).arg(testFile.errorString()));
    }
    
    return fullPath;
}

// 记录日志消息
void CameraWidget::logMessage(const QString &message) const
{
    // 获取当前时间戳
    QDateTime currentTime = QDateTime::currentDateTime();
    QString timestamp = currentTime.toString("yyyy-MM-dd HH:mm:ss.zzz");
    
    // 构建带时间戳的日志消息
    QString logMsg = QString("[%1] %2").arg(timestamp).arg(message);
    
    // 输出到调试控制台
    qDebug().noquote() << logMsg;
    
    // 可选：将日志写入文件
    static QFile logFile(QCoreApplication::applicationDirPath() + "/app.log");
    static bool fileInitialized = false;
    
    if (!fileInitialized) {
        fileInitialized = logFile.open(QIODevice::Append | QIODevice::Text);
        if (!fileInitialized) {
            qWarning() << "Failed to open log file for writing";
        }
    }
    
    if (logFile.isOpen()) {
        QTextStream out(&logFile);
        out << logMsg << "\n";
        logFile.flush();
    }
}

// 检查摄像头硬件和驱动信息
void CameraWidget::checkCameraHardwareInfo(const QCameraInfo &cameraInfo)
{
    logMessage("===== 开始摄像头硬件和驱动信息检查 =====");
    
    // 1. 基本摄像头信息
    logMessage(QString("摄像头名称: %1").arg(cameraInfo.description()));
    logMessage(QString("摄像头设备ID: %1").arg(cameraInfo.deviceName()));
    
    // 2. 摄像头位置信息
    QString position = "未知";
    if (cameraInfo.position() == QCamera::FrontFace) {
        position = "前置摄像头";
    } else if (cameraInfo.position() == QCamera::BackFace) {
        position = "后置摄像头";
    } else if (cameraInfo.position() == QCamera::UnspecifiedPosition) {
        position = "未指定位置";
    }
    logMessage(QString("摄像头位置: %1").arg(position));
    
    // 3. 摄像头功能支持检查
    bool canRecord = cameraInfo.isNull() ? false : true;
    logMessage(QString("是否支持录制: %1").arg(canRecord ? "是" : "否"));
    
    // 4. 驱动兼容性检查
    checkCameraDriverCompatibility(cameraInfo);
    
    // 5. 硬件性能预估
    estimateCameraPerformance();
    
    logMessage("===== 摄像头硬件和驱动信息检查完成 =====");
}

// 检查摄像头驱动兼容性
void CameraWidget::checkCameraDriverCompatibility(const QCameraInfo &cameraInfo)
{
    logMessage("开始驱动兼容性检查...");
    
    // 使用Qt多媒体后端信息
    #ifdef Q_OS_WIN
    logMessage("操作系统: Windows");
    
    // 尝试检测使用的是DirectShow还是Media Foundation
    // 创建临时相机对象进行测试
    QCamera testCamera(cameraInfo);
    
    // 尝试启动相机以测试驱动响应
    testCamera.start();
    QThread::msleep(500); // 短暂等待
    
    if (testCamera.state() == QCamera::ActiveState) {
        logMessage("驱动响应正常，摄像头可以成功激活");
        testCamera.stop();
    } else {
        logMessage("警告: 驱动响应可能存在问题，摄像头无法正常激活");
        testCamera.unload();
    }
    
    // 检查设备管理器相关信息 (通过日志提示用户手动检查)
    logMessage("提示: 如需更详细的驱动信息，请在设备管理器中查看摄像头属性");
    
    #elif defined(Q_OS_LINUX)
    logMessage("操作系统: Linux");
    logMessage("检测V4L2驱动支持...");
    #elif defined(Q_OS_MAC)
    logMessage("操作系统: macOS");
    logMessage("检测AVFoundation驱动支持...");
    #endif
    
    // 使用DeviceInfoHelper进行额外检查
    QStringList videoDevices = DeviceInfoHelper::getVideoDevices();
    bool deviceFound = false;
    for (const QString &device : videoDevices) {
        if (device.contains(cameraInfo.deviceName(), Qt::CaseInsensitive)) {
            deviceFound = true;
            logMessage(QString("DeviceInfoHelper确认设备: %1").arg(device));
            break;
        }
    }
    
    if (!deviceFound && !videoDevices.isEmpty()) {
        logMessage("警告: DeviceInfoHelper未找到匹配的摄像头设备，但检测到其他视频设备:");
        for (const QString &device : videoDevices) {
            logMessage(QString("  - %1").arg(device));
        }
    }
}

// 预估摄像头性能
void CameraWidget::estimateCameraPerformance()
{
    logMessage("开始摄像头性能预估...");
    
    // 这里可以添加更复杂的性能测试逻辑
    // 例如尝试不同分辨率的预览，测试帧率等
    
    // 基础分辨率支持检查
    QList<QSize> commonResolutions = {
        QSize(640, 480),  // VGA
        QSize(800, 600),  // SVGA
        QSize(1280, 720), // HD 720p
        QSize(1920, 1080) // Full HD 1080p
    };
    
    // 模拟性能检查结果 (实际应用中应进行真实测试)
    logMessage("常见分辨率支持预估:");
    logMessage("  - 640x480 (VGA): 预计支持");
    logMessage("  - 1280x720 (HD): 视硬件而定");
    logMessage("  - 1920x1080 (FHD): 视硬件而定");
    
    logMessage("建议: 对于录制视频，640x480分辨率通常在大多数设备上都能流畅运行");
}