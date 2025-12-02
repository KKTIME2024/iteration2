#include <iostream>
#include <QApplication>
#include <QtMultimediaWidgets/QVideoWidget>
#include <QMediaPlaylist>
#include <string>
#include <vector>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QSlider>
#include <QtWidgets/QLabel>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QStackedWidget>
#include <QtCore/QFileInfo>
#include <QtWidgets/QFileIconProvider>
#include <QDesktopServices>
#include <QImageReader>
#include <QMessageBox>
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QStyle>
#include <QTimer>
#include <QMultimedia>
#include <QKeyEvent>
#include "the_player.h"
#include "the_button.h"
#include "camerawidget.h"
#include "screencapturer.h"

std::vector<TheButtonInfo> getInfoIn(std::string loc) {

    std::vector<TheButtonInfo> out =  std::vector<TheButtonInfo>();
    QDir dir(QString::fromStdString(loc));
    QDirIterator it(dir);

    while (it.hasNext()) {

        QString f = it.next();

        if (f.contains(".")) {
#if defined(_WIN32)
            if (f.contains(".wmv", Qt::CaseInsensitive) || f.contains(".mp4", Qt::CaseInsensitive) || f.contains(".mov", Qt::CaseInsensitive) || 
                f.contains(".avi", Qt::CaseInsensitive) || f.contains(".mkv", Qt::CaseInsensitive) || f.contains(".flv", Qt::CaseInsensitive) ||
                f.contains(".webm", Qt::CaseInsensitive) || f.contains(".mpeg", Qt::CaseInsensitive) || f.contains(".mpg", Qt::CaseInsensitive))  {
#else
            if (f.contains(".mp4", Qt::CaseInsensitive) || f.contains(".mov", Qt::CaseInsensitive) || 
                f.contains(".avi", Qt::CaseInsensitive) || f.contains(".mkv", Qt::CaseInsensitive) || f.contains(".flv", Qt::CaseInsensitive) ||
                f.contains(".webm", Qt::CaseInsensitive) || f.contains(".mpeg", Qt::CaseInsensitive) || f.contains(".mpg", Qt::CaseInsensitive))  {
#endif

            QString thumb = f.left(f.length() - 4) + ".png";
            QIcon* ico;
            
            if (QFile(thumb).exists()) {
                QImageReader *imageReader = new QImageReader(thumb);
                    QImage sprite = imageReader->read();
                    if (!sprite.isNull()) {
                        ico = new QIcon(QPixmap::fromImage(sprite));
                    } else {
                        qDebug() << "warning: could not process thumbnail " << thumb << ", using default icon" << Qt::endl;
                        ico = new QIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
                    }
            } else {
                qDebug() << "warning: could not find thumbnail " << thumb << ", using default icon" << Qt::endl;
                ico = new QIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
            }
            
            QUrl* url = new QUrl(QUrl::fromLocalFile(f));
            out.push_back(TheButtonInfo(url, ico));
            }
        }
    }

    return out;
}

int main(int argc, char *argv[]) {

    qDebug() << "Qt version: " << QT_VERSION_STR << Qt::endl;

    QApplication app(argc, argv);
    
    // 添加多媒体后端检查
    qDebug() << "Supported mime types:" << QMediaPlayer::supportedMimeTypes();
    
    // 检查可用相机
    QList<QCameraInfo> cameras = QCameraInfo::availableCameras();
    for (const QCameraInfo &cameraInfo : cameras) {
        qDebug() << "Camera:" << cameraInfo.description() 
                 << "Position:" << cameraInfo.position();
    }

    std::vector<TheButtonInfo> videos;

    if (argc == 2)
        videos = getInfoIn(std::string(argv[1]));

    if (videos.size() == 0) {
        videos = getInfoIn("videos");
    }

    if (videos.size() == 0) {
        QMessageBox::information(
                    NULL,
                    QString("Tomeo"),
                    QString("no videos found! Try adding a command line argument with the video folder location."));
        exit(-1);
    }

    // 创建视频播放相关组件
    QVideoWidget *videoWidget = new QVideoWidget;

    ThePlayer *player = new ThePlayer;
    player->setVideoOutput(videoWidget);

    QWidget *buttonWidget = new QWidget();
    std::vector<TheButton*> buttons;
    QHBoxLayout *layout = new QHBoxLayout();
    buttonWidget->setLayout(layout);

    for (int i = 0; i < 4; i++) {
        TheButton *button = new TheButton(buttonWidget);
        QObject::connect(button, &TheButton::jumpTo, player, &ThePlayer::jumpTo);
        buttons.push_back(button);
        layout->addWidget(button);
        button->init(&videos.at(i));
    }

    std::vector<TheButtonInfo*>* videoInfos = new std::vector<TheButtonInfo*>();
    for (auto& info : videos) {
        videoInfos->push_back(&info);
    }
    player->setContent(&buttons, videoInfos);
    
    // 创建相机相关组件
    CameraWidget *cameraWidget = new CameraWidget();
    
    // 创建屏幕录制组件
    ScreenCapturer *screenCapturer = new ScreenCapturer();
    
    // 创建模式切换按钮
    QPushButton *modeToggleButton = new QPushButton("Switch to Camera Mode");
    bool isCameraMode = false;
    
    // 创建视频控制界面
    QWidget *videoControlWidget = new QWidget();
    QVBoxLayout *videoControlLayout = new QVBoxLayout();
    videoControlWidget->setLayout(videoControlLayout);
    
    QHBoxLayout *progressLayout = new QHBoxLayout();
    QLabel *currentTimeLabel = new QLabel("00:00");
    QSlider *progressSlider = new QSlider(Qt::Horizontal);
    progressSlider->setRange(0, 0);
    QLabel *totalTimeLabel = new QLabel("00:00");
    
    // 创建拖拽时显示的实时时间戳标签
    QLabel *dragTimeLabel = new QLabel();
    dragTimeLabel->setStyleSheet(R"(
        QLabel {
            background-color: rgba(0, 0, 0, 0.8);
            color: #ffffff;
            padding: 6px 12px;
            border-radius: 6px;
            font-size: 16px;
            font-weight: 500;
        }
    )");
    dragTimeLabel->hide();
    videoControlWidget->layout()->addWidget(dragTimeLabel);
    
    progressLayout->addWidget(currentTimeLabel);
    progressLayout->addWidget(progressSlider);
    progressLayout->addWidget(totalTimeLabel);
    
    QObject::connect(player, &QMediaPlayer::durationChanged, [progressSlider, totalTimeLabel](qint64 duration) {
        progressSlider->setRange(0, duration);
        QTime totalTime(0, 0);
        totalTime = totalTime.addMSecs(duration);
        totalTimeLabel->setText(totalTime.toString("mm:ss"));
    });
    
    QObject::connect(player, &QMediaPlayer::positionChanged, [progressSlider, currentTimeLabel](qint64 position) {
        progressSlider->setValue(position);
        QTime currentTime(0, 0);
        currentTime = currentTime.addMSecs(position);
        currentTimeLabel->setText(currentTime.toString("mm:ss"));
    });
    
    // 显示拖拽时的实时时间戳
    QObject::connect(progressSlider, &QSlider::sliderPressed, [dragTimeLabel]() {
        dragTimeLabel->show();
    });
    
    QObject::connect(progressSlider, &QSlider::sliderMoved, [player, dragTimeLabel, progressSlider]() {
        qint64 position = progressSlider->value();
        QTime dragTime(0, 0);
        dragTime = dragTime.addMSecs(position);
        dragTimeLabel->setText(dragTime.toString("mm:ss"));
        
        // 计算并设置标签位置
        QPoint globalPos = progressSlider->mapToGlobal(QPoint(0, 0));
        int x = globalPos.x() + (progressSlider->width() * progressSlider->value()) / (progressSlider->maximum() - progressSlider->minimum()) - dragTimeLabel->width() / 2;
        int y = globalPos.y() - dragTimeLabel->height() - 10;
        dragTimeLabel->move(x, y);
        
        // 预览效果：显示新的时间戳，但不立即更改播放位置
    });
    
    QObject::connect(progressSlider, &QSlider::sliderReleased, [player, dragTimeLabel, progressSlider]() {
        // 拖动结束后，设置实际播放位置
        player->setPosition(progressSlider->value());
        dragTimeLabel->hide();
    });
    
    // 进度条点击事件处理 - 使用事件过滤器
    class ProgressSliderEventFilter : public QObject {
    protected:
        bool eventFilter(QObject *obj, QEvent *event) override {
            if (event->type() == QEvent::MouseButtonPress) {
                QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
                QSlider *slider = static_cast<QSlider*>(obj);
                int value = (mouseEvent->pos().x() * slider->maximum()) / slider->width();
                slider->setValue(value);
                return true;
            }
            return QObject::eventFilter(obj, event);
        }
    };
    progressSlider->installEventFilter(new ProgressSliderEventFilter());
    
    QHBoxLayout *videoButtonLayout = new QHBoxLayout();
    
    QPushButton *previousButton = new QPushButton();
    previousButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaSkipBackward));
    previousButton->setToolTip("Previous Video");
    QObject::connect(previousButton, &QPushButton::clicked, player, &ThePlayer::playPrevious);
    
    // 创建加载指示器
    QLabel *loadingIndicator = new QLabel();
    loadingIndicator->setFixedSize(24, 24);
    loadingIndicator->setStyleSheet(R"(
        QLabel {
            background: transparent;
        }
        QLabel::before {
            content: '';
            position: absolute;
            top: 0;
            left: 0;
            width: 24px;
            height: 24px;
            border: 3px solid rgba(255, 255, 255, 0.3);
            border-radius: 50%;
            border-top-color: #4a90e2;
            animation: spin 1s linear infinite;
        }
        @keyframes spin {
            to { transform: rotate(360deg); }
        }
    )");
    loadingIndicator->hide();
    
    QPushButton *playButton = new QPushButton();
    playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
    playButton->setFixedSize(40, 40);
    playButton->setToolTip("Play/Pause");
    QObject::connect(playButton, &QPushButton::clicked, [player, playButton]() {
        if (player->state() == QMediaPlayer::PlayingState) {
            player->pause();
            playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
        } else {
            player->play();
            playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPause));
        }
    });
    
    QPushButton *nextButton = new QPushButton();
    nextButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaSkipForward));
    nextButton->setToolTip("Next Video");
    QObject::connect(nextButton, &QPushButton::clicked, player, &ThePlayer::playNext);
    
    // 播放状态变化处理
    QObject::connect(player, &QMediaPlayer::stateChanged, [playButton](QMediaPlayer::State state) {
        if (state == QMediaPlayer::PlayingState) {
            playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPause));
        } else {
            playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
        }
    });
    
    // 缓冲状态处理
    QObject::connect(player, &QMediaPlayer::mediaStatusChanged, [loadingIndicator, playButton](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::BufferingMedia || status == QMediaPlayer::BufferedMedia) {
            loadingIndicator->show();
        } else {
            loadingIndicator->hide();
        }
    });
    
    // 将加载指示器添加到视频控制布局中
    QHBoxLayout *playbackLayout = new QHBoxLayout();
    // 设置统一按钮大小，确保对齐
    previousButton->setFixedSize(40, 40);
    nextButton->setFixedSize(40, 40);
    loadingIndicator->setFixedSize(40, 40);
    // 设置布局对齐方式
    playbackLayout->addWidget(previousButton, 0, Qt::AlignVCenter);
    playbackLayout->addWidget(playButton, 0, Qt::AlignVCenter);
    playbackLayout->addWidget(loadingIndicator, 0, Qt::AlignVCenter);
    playbackLayout->addWidget(nextButton, 0, Qt::AlignVCenter);
    playbackLayout->setSpacing(12);
    playbackLayout->setAlignment(Qt::AlignCenter);
    
    QPushButton *playModeButton = new QPushButton("Play Mode: Normal");
    playModeButton->setToolTip("Cycle Play Modes: Normal → Shuffle → Loop");
    QObject::connect(playModeButton, &QPushButton::clicked, [player, playModeButton]() {
        PlayMode currentMode = player->getPlayMode();
        PlayMode nextMode;
        QString modeText;
        
        switch (currentMode) {
            case Normal:
                nextMode = Shuffle;
                modeText = "Play Mode: Shuffle";
                break;
            case Shuffle:
                nextMode = Loop;
                modeText = "Play Mode: Loop";
                break;
            case Loop:
                nextMode = Normal;
                modeText = "Play Mode: Normal";
                break;
        }
        
        player->setPlayMode(nextMode);
        playModeButton->setText(modeText);
    });
    
    QPushButton *speedButton = new QPushButton("Speed: 1.0x");
    speedButton->setToolTip("Cycle Playback Speed: 1.0x → 1.5x → 2.0x → 0.5x");
    
    // 添加播放速度重置按钮
    QPushButton *resetSpeedButton = new QPushButton();
    resetSpeedButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_BrowserReload));
    resetSpeedButton->setToolTip("Reset Speed to 1.0x");
    resetSpeedButton->setFixedSize(32, 32);
    
    // 速度切换逻辑
    auto updateSpeedButton = [player, speedButton](int speed) {
        player->setPlaybackSpeed(speed);
        QString speedText;
        switch (speed) {
            case Speed0_5x:
                speedText = "Speed: 0.5x";
                break;
            case Speed1_0x:
                speedText = "Speed: 1.0x";
                break;
            case Speed1_5x:
                speedText = "Speed: 1.5x";
                break;
            case Speed2_0x:
                speedText = "Speed: 2.0x";
                break;
            default:
                speedText = "Speed: 1.0x";
                break;
        }
        speedButton->setText(speedText);
    };
    
    QObject::connect(speedButton, &QPushButton::clicked, [player, speedButton, updateSpeedButton]() {
        int currentSpeed = player->getPlaybackSpeed();
        int nextSpeed;
        
        switch (currentSpeed) {
            case Speed1_0x:
                nextSpeed = Speed1_5x;
                break;
            case Speed1_5x:
                nextSpeed = Speed2_0x;
                break;
            case Speed2_0x:
                nextSpeed = Speed0_5x;
                break;
            case Speed0_5x:
                nextSpeed = Speed1_0x;
                break;
            default:
                nextSpeed = Speed1_0x;
                break;
        }
        
        updateSpeedButton(nextSpeed);
    });
    
    // 重置速度按钮功能
    QObject::connect(resetSpeedButton, &QPushButton::clicked, [updateSpeedButton]() {
        updateSpeedButton(Speed1_0x);
    });
    
    QPushButton *favoriteButton = new QPushButton();
    favoriteButton->setText(" ♡ Favorite");
    favoriteButton->setToolTip("Add/Remove from Favorites");
    
    // 定义更新收藏按钮状态的函数
    auto updateFavoriteButton = [player, favoriteButton]() {
        if (player->getCurrentVideo()) {
            if (player->isFavorite(player->getCurrentVideo())) {
                favoriteButton->setText(" ♥ Unfavorite");
                favoriteButton->setStyleSheet("color: gold; background-color: rgba(74, 144, 226, 0.8); border: 1px solid #5aa0f2; opacity: 0.8; font-size: 14px;");
            } else {
                favoriteButton->setText(" ♡ Favorite");
                favoriteButton->setStyleSheet("background-color: rgba(74, 144, 226, 0.8); border: 1px solid #5aa0f2; opacity: 0.8; font-size: 14px;");
            }
        }
    };
    
    // 初始更新收藏按钮状态
    updateFavoriteButton();
    
    // 点击收藏按钮时更新状态
    QObject::connect(favoriteButton, &QPushButton::clicked, [player, updateFavoriteButton]() {
        player->toggleFavorite();
        updateFavoriteButton();
    });
    
    // 当视频切换时更新收藏按钮状态
    QObject::connect(player, &QMediaPlayer::mediaStatusChanged, [player, updateFavoriteButton](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::LoadedMedia) {
            updateFavoriteButton();
        }
    });
    
    // 当当前视频改变时立即更新收藏按钮状态
    QObject::connect(player, &ThePlayer::currentVideoChanged, updateFavoriteButton);
    
    QPushButton *infoButton = new QPushButton("Info");
    infoButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MessageBoxInformation));
    infoButton->setToolTip("Show Video Information");
    QObject::connect(infoButton, &QPushButton::clicked, [player]() {
        if (player->getCurrentVideo()) {
            QString info = player->getVideoInfo(player->getCurrentVideo());
            QMessageBox::information(nullptr, "Video Info", info);
        }
    });
    
    QPushButton *favoritesListViewButton = new QPushButton("Favorites List");
    favoritesListViewButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_CommandLink));
    favoritesListViewButton->setToolTip("Toggle Favorites View");
    QObject::connect(favoritesListViewButton, &QPushButton::clicked, [player, favoritesListViewButton]() {
        player->toggleFavoritesView();
        // 更新按钮文本，反映当前视图状态
        if (player->isInFavoritesView()) {
            favoritesListViewButton->setText("All Videos");
        } else {
            favoritesListViewButton->setText("Favorites List");
        }
    });
    
    QLabel *volumeLabel = new QLabel("Volume:");
    QSlider *volumeSlider = new QSlider(Qt::Horizontal);
    volumeSlider->setRange(0, 100);
    volumeSlider->setValue(50);
    volumeSlider->setToolTip("Adjust Volume");
    player->setVolume(50);
    
    // 创建音量变化的视觉反馈标签
    QLabel *volumeFeedbackLabel = new QLabel();
    volumeFeedbackLabel->setStyleSheet(R"(
        QLabel {
            background-color: rgba(0, 0, 0, 0.8);
            color: #ffffff;
            padding: 6px 12px;
            border-radius: 6px;
            font-size: 16px;
            font-weight: 500;
        }
    )");
    volumeFeedbackLabel->hide();
    videoControlWidget->layout()->addWidget(volumeFeedbackLabel);
    
    // 创建音量变化反馈的定时器
    QTimer *volumeFeedbackTimer = new QTimer(videoControlWidget);
    volumeFeedbackTimer->setSingleShot(true);
    volumeFeedbackTimer->setInterval(1000);
    
    // 音量变化时显示视觉反馈
    QObject::connect(volumeSlider, &QSlider::valueChanged, [player, volumeFeedbackLabel, volumeFeedbackTimer, volumeSlider]() {
        player->setVolume(volumeSlider->value());
        
        // 更新反馈标签内容
        volumeFeedbackLabel->setText(QString("%1%").arg(volumeSlider->value()));
        
        // 计算并设置标签位置
        QPoint globalPos = volumeSlider->mapToGlobal(QPoint(volumeSlider->width() * volumeSlider->value() / 100, 0));
        int x = globalPos.x() - volumeFeedbackLabel->width() / 2;
        int y = globalPos.y() - volumeFeedbackLabel->height() - 10;
        volumeFeedbackLabel->move(x, y);
        
        // 显示反馈标签
        volumeFeedbackLabel->show();
        
        // 重启定时器，1秒后隐藏
        volumeFeedbackTimer->start();
    });
    
    // 定时器超时后隐藏反馈标签
    QObject::connect(volumeFeedbackTimer, &QTimer::timeout, [volumeFeedbackLabel]() {
        volumeFeedbackLabel->hide();
    });
    
    QPushButton *muteButton = new QPushButton();
    muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolume));
    muteButton->setToolTip("Mute/Unmute Audio (Press M)");
    
    // 保存音量值，用于静音/取消静音
    int savedVolume = 50;
    
    QObject::connect(muteButton, &QPushButton::clicked, [player, muteButton, volumeSlider, &savedVolume, volumeFeedbackLabel, volumeFeedbackTimer]() {
        if (player->isMuted()) {
            // 取消静音，恢复之前的音量
            player->setMuted(false);
            player->setVolume(savedVolume);
            volumeSlider->setValue(savedVolume);
            muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolume));
            
            // 显示音量恢复的反馈
            volumeFeedbackLabel->setText(QString("%1%").arg(savedVolume));
            QPoint globalPos = volumeSlider->mapToGlobal(QPoint(volumeSlider->width() * savedVolume / 100, 0));
            int x = globalPos.x() - volumeFeedbackLabel->width() / 2;
            int y = globalPos.y() - volumeFeedbackLabel->height() - 10;
            volumeFeedbackLabel->move(x, y);
            volumeFeedbackLabel->show();
            volumeFeedbackTimer->start();
        } else {
            // 静音，保存当前音量
            savedVolume = volumeSlider->value();
            player->setMuted(true);
            volumeSlider->setValue(0);
            muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolumeMuted));
            
            // 显示静音的反馈
            volumeFeedbackLabel->setText("Muted");
            QPoint globalPos = volumeSlider->mapToGlobal(QPoint(0, 0));
            int x = globalPos.x() - volumeFeedbackLabel->width() / 2;
            int y = globalPos.y() - volumeFeedbackLabel->height() - 10;
            volumeFeedbackLabel->move(x, y);
            volumeFeedbackLabel->show();
            volumeFeedbackTimer->start();
        }
    });
    
    QPushButton *fullScreenButton = new QPushButton();
    // 使用更标准的四角扩展图标
    fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarMaxButton));
    fullScreenButton->setToolTip("Toggle Full Screen (Press F)");
    
    QObject::connect(fullScreenButton, &QPushButton::clicked, [videoWidget, cameraWidget, isCameraMode, fullScreenButton]() {
        if (!isCameraMode) {
            if (videoWidget->isFullScreen()) {
                videoWidget->showNormal();
                // 切换为全屏图标
                fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarMaxButton));
            } else {
                videoWidget->showFullScreen();
                // 切换为退出全屏图标
                fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarNormalButton));
            }
        } else {
            if (cameraWidget->isFullScreen()) {
                cameraWidget->showNormal();
                // 切换为全屏图标
                fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarMaxButton));
            } else {
                cameraWidget->showFullScreen();
                // 切换为退出全屏图标
                fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarNormalButton));
            }
        }
    });
    
    // 实现常用控制按钮的统一样式
    QString buttonBaseStyle = R"(
        QPushButton {
            background-color: rgba(26, 26, 26, 0.95);
            color: #ffffff;
            border: 2px solid #5aa0f2;
            border-radius: 8px;
            padding: 10px 20px;
            font-size: 18px;
            font-weight: 500;
            transition: all 0.2s ease;
            opacity: 1;
            min-height: 44px;
            vertical-align: middle;
        }
        QPushButton:hover {
            background-color: rgba(74, 144, 226, 0.9);
            border-color: #6ab0f2;
            opacity: 1;
        }
        QPushButton:pressed {
            background-color: rgba(64, 134, 216, 1.0);
        }
        /* 提高图标对比度 */
        QPushButton[icon="true"] {
            color: #ffffff;
        }
        /* 使用滤镜增强图标对比度 */
        QPushButton {
            filter: brightness(1.2);
        }
    )";
    
    // 应用统一样式到所有控制按钮
    previousButton->setStyleSheet(buttonBaseStyle);
    playButton->setStyleSheet(buttonBaseStyle + " QPushButton { min-width: 48px; min-height: 48px; font-size: 18px; }");
    nextButton->setStyleSheet(buttonBaseStyle);
    playModeButton->setStyleSheet(buttonBaseStyle);
    speedButton->setStyleSheet(buttonBaseStyle);
    infoButton->setStyleSheet(buttonBaseStyle);
    favoritesListViewButton->setStyleSheet(buttonBaseStyle);
    muteButton->setStyleSheet(buttonBaseStyle);
    fullScreenButton->setStyleSheet(buttonBaseStyle);
    resetSpeedButton->setStyleSheet(buttonBaseStyle + " QPushButton { padding: 0; min-width: 40px; min-height: 40px; }");
    
    // 更新收藏按钮的样式
    updateFavoriteButton();
    
    // 将加载指示器添加到视频控制布局中
    videoButtonLayout->addLayout(playbackLayout, 0);
    
    // 将速度按钮和重置速度按钮放在一个水平布局中
    QHBoxLayout *speedLayout = new QHBoxLayout();
    speedLayout->addWidget(speedButton, 0, Qt::AlignVCenter);
    speedLayout->addWidget(resetSpeedButton, 0, Qt::AlignVCenter);
    speedLayout->setSpacing(8);
    speedLayout->setAlignment(Qt::AlignVCenter);
    
    // 确保重置按钮与速度按钮高度一致
    resetSpeedButton->setFixedSize(36, 36);
    // 设置重置按钮的样式，确保图标居中
    resetSpeedButton->setStyleSheet(buttonBaseStyle + " QPushButton { padding: 0; }");
    
    // 设置音量滑块的宽度
    volumeSlider->setFixedWidth(120);
    
    // 设置视频控制布局的间距和对齐方式
    videoButtonLayout->setSpacing(15);
    videoButtonLayout->setAlignment(Qt::AlignVCenter);
    
    videoButtonLayout->addWidget(playModeButton, 0, Qt::AlignVCenter);
    videoButtonLayout->addLayout(speedLayout);
    videoButtonLayout->addWidget(favoriteButton, 0, Qt::AlignVCenter);
    videoButtonLayout->addWidget(infoButton, 0, Qt::AlignVCenter);
    videoButtonLayout->addWidget(favoritesListViewButton, 0, Qt::AlignVCenter);
    
    videoButtonLayout->addStretch();
    
    videoButtonLayout->addWidget(volumeLabel, 0, Qt::AlignVCenter);
    videoButtonLayout->addWidget(volumeSlider, 0, Qt::AlignVCenter);
    videoButtonLayout->addWidget(muteButton, 0, Qt::AlignVCenter);
    videoButtonLayout->addWidget(fullScreenButton, 0, Qt::AlignVCenter);
    
    videoControlLayout->addLayout(progressLayout);
    videoControlLayout->addLayout(videoButtonLayout);
    
    // 创建相机控制界面
    QWidget *cameraControlWidget = new QWidget();
    QVBoxLayout *cameraControlLayout = new QVBoxLayout();
    cameraControlWidget->setLayout(cameraControlLayout);
    
    // 相机控制部分
    QGroupBox *cameraGroup = new QGroupBox("Camera Control");
    QHBoxLayout *cameraGroupLayout = new QHBoxLayout();
    cameraGroup->setLayout(cameraGroupLayout);
    cameraGroupLayout->setSpacing(12);
    cameraGroupLayout->setAlignment(Qt::AlignCenter);
    
    QPushButton *capturePhotoButton = new QPushButton("Capture Photo");
    QPushButton *startRecordingButton = new QPushButton("Start Recording");
    QPushButton *stopRecordingButton = new QPushButton("Stop Recording");
    QPushButton *toggleCameraButton = new QPushButton("Toggle Camera");
    
    // 初始状态：停止按钮禁用
    stopRecordingButton->setEnabled(false);
    
    // 应用统一样式到相机控制按钮
    capturePhotoButton->setStyleSheet(buttonBaseStyle);
    startRecordingButton->setStyleSheet(buttonBaseStyle);
    stopRecordingButton->setStyleSheet(buttonBaseStyle);
    toggleCameraButton->setStyleSheet(buttonBaseStyle);
    
    QObject::connect(capturePhotoButton, &QPushButton::clicked, cameraWidget, &CameraWidget::capturePhoto);
    
    // 开始录制按钮连接
    QObject::connect(startRecordingButton, &QPushButton::clicked, [cameraWidget, startRecordingButton, stopRecordingButton]() {
        cameraWidget->startRecording();
        startRecordingButton->setEnabled(false);
        stopRecordingButton->setEnabled(true);
    });
    
    // 停止录制按钮连接
    QObject::connect(stopRecordingButton, &QPushButton::clicked, [cameraWidget, startRecordingButton, stopRecordingButton]() {
        cameraWidget->stopRecording();
        startRecordingButton->setEnabled(true);
        stopRecordingButton->setEnabled(false);
    });
    
    // 新视频录制完成信号处理
    QObject::connect(cameraWidget, &CameraWidget::videoRecorded, [&buttons, &videoInfos, &videos, player, buttonWidget, layout](const QString &videoPath) {
        qDebug() << "新视频已录制完成:" << videoPath;
        
        // 创建新视频的按钮信息
        QIcon* ico = new QIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
        QUrl* url = new QUrl(QUrl::fromLocalFile(videoPath));
        
        // 添加到视频列表
        videos.push_back(TheButtonInfo(url, ico));
        videoInfos->push_back(&videos.back());
        
        // 如果按钮数量少于4个，添加新按钮
        if (buttons.size() < 4) {
            TheButton *button = new TheButton(buttonWidget);
            QObject::connect(button, &TheButton::jumpTo, player, &ThePlayer::jumpTo);
            buttons.push_back(button);
            layout->addWidget(button);
            button->init(&videos.at(videos.size() - 1));
        }
        
        // 更新player的内容
        player->setContent(&buttons, videoInfos);
    });
    
    QObject::connect(toggleCameraButton, &QPushButton::clicked, cameraWidget, &CameraWidget::toggleCamera);
    
    cameraGroupLayout->addWidget(capturePhotoButton, 0, Qt::AlignVCenter);
    cameraGroupLayout->addWidget(startRecordingButton, 0, Qt::AlignVCenter);
    cameraGroupLayout->addWidget(stopRecordingButton, 0, Qt::AlignVCenter);
    cameraGroupLayout->addWidget(toggleCameraButton, 0, Qt::AlignVCenter);
    
    // 屏幕录制部分
    QGroupBox *screenGroup = new QGroupBox("Screen Recording");
    QHBoxLayout *screenGroupLayout = new QHBoxLayout();
    screenGroup->setLayout(screenGroupLayout);
    screenGroupLayout->setSpacing(12);
    screenGroupLayout->setAlignment(Qt::AlignCenter);
    
    QPushButton *startScreenButton = new QPushButton("Start Screen Capture");
    QPushButton *stopScreenButton = new QPushButton("Stop Screen Capture");
    
    // 初始状态：停止按钮禁用
    stopScreenButton->setEnabled(false);
    
    // 应用统一样式到屏幕录制按钮
    startScreenButton->setStyleSheet(buttonBaseStyle);
    stopScreenButton->setStyleSheet(buttonBaseStyle);
    
    // 开始屏幕录制按钮连接
    QObject::connect(startScreenButton, &QPushButton::clicked, [screenCapturer, startScreenButton, stopScreenButton]() {
        screenCapturer->startCapture();
        startScreenButton->setEnabled(false);
        stopScreenButton->setEnabled(true);
    });
    
    // 停止屏幕录制按钮连接
    QObject::connect(stopScreenButton, &QPushButton::clicked, [screenCapturer, startScreenButton, stopScreenButton]() {
        screenCapturer->stopCapture();
        startScreenButton->setEnabled(true);
        stopScreenButton->setEnabled(false);
    });
    
    // 屏幕录制状态信号处理
    QObject::connect(screenCapturer, &ScreenCapturer::captureStarted, []() {
        qDebug() << "Screen capture started";
    });
    
    QObject::connect(screenCapturer, &ScreenCapturer::captureStopped, [](QString filePath) {
        qDebug() << "Screen capture stopped. File saved to:" << filePath;
    });
    
    QObject::connect(screenCapturer, &ScreenCapturer::captureError, [](QString errorMessage) {
        qDebug() << "Screen capture error:" << errorMessage;
        QMessageBox::warning(nullptr, "Screen Capture Error", errorMessage);
    });
    
    QObject::connect(screenCapturer, &ScreenCapturer::outputReady, [](QString output) {
        qDebug() << "Screen capture output:" << output;
    });
    
    screenGroupLayout->addWidget(startScreenButton, 0, Qt::AlignVCenter);
    screenGroupLayout->addWidget(stopScreenButton, 0, Qt::AlignVCenter);
    
    // 设置相机控制布局
    cameraControlLayout->setSpacing(20);
    cameraControlLayout->setAlignment(Qt::AlignCenter);
    
    // 添加到相机控制布局
    cameraControlLayout->addWidget(cameraGroup);
    cameraControlLayout->addWidget(screenGroup);
    
    // 创建主窗口布局
    QWidget window;
    QVBoxLayout *mainLayout = new QVBoxLayout();
    window.setLayout(mainLayout);
    window.setWindowTitle("tomeo");
    window.setMinimumSize(800, 680);
    
    // 优化颜色对比度，提高可访问性
    QString accessibleStyle = R"(
        QWidget {
            color: #ffffff; /* 白色文本，提高对比度 */
            background-color: #1a1a1a; /* 深灰色背景 */
            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
            font-size: 18px; /* 增大整体字体大小 */
        }
        QPushButton {
            color: #ffffff; /* 白色文本 */
            background-color: rgba(74, 144, 226, 0.9); /* 高对比度的蓝色背景 */
            border: 2px solid #5aa0f2; /* 蓝色边框，提高可见性 */
            border-radius: 8px;
            padding: 12px 24px;
            font-size: 18px; /* 增大字体，提高可读性 */
            transition: all 0.2s ease;
            opacity: 1;
            min-height: 44px; /* 统一按钮高度，确保对齐 */
            vertical-align: middle;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: rgba(84, 154, 236, 0.95); /* 悬停时更亮的蓝色 */
            border-color: #6ab0f2;
            opacity: 1;
        }
        QPushButton:pressed {
            background-color: rgba(74, 144, 226, 1.0);
        }
        QSlider::groove:horizontal {
            height: 12px; /* 更宽的滑块槽，提高可点击性 */
            background: rgba(255, 255, 255, 0.3); /* 更明显的背景 */
            border-radius: 6px;
        }
        QSlider::handle:horizontal {
            width: 22px; /* 更大的滑块手柄，提高可拖拽性 */
            height: 22px;
            background: #4a90e2; /* 高对比度的蓝色 */
            border-radius: 50%;
            margin: -5px 0;
            transition: all 0.2s ease;
        }
        QSlider::handle:horizontal:hover {
            background: #5aa0f2; /* 悬停时更亮的蓝色 */
            transform: scale(1.3); /* 悬停时放大，提高可见性 */
        }
        QLabel {
            color: #ffffff; /* 白色文本，提高对比度 */
            font-size: 18px; /* 增大字体，提高可读性 */
            font-weight: 600; /* 略微加粗，提高可读性 */
            min-height: 28px;
        }
        /* 提高图标对比度 */
        QAbstractButton {
            color: #ffffff;
        }
    )";
    
    // 应用可访问性样式
    window.setStyleSheet(accessibleStyle);
    
    // 创建视频/相机显示区域
    QStackedWidget *displayStack = new QStackedWidget();
    displayStack->setStyleSheet("border-radius: 8px 8px 0 0; overflow: hidden;");
    displayStack->addWidget(videoWidget);
    displayStack->addWidget(cameraWidget);
    
    // 设置视频控件样式
    videoWidget->setStyleSheet("background-color: #000000; border-radius: 8px 8px 0 0; overflow: hidden;");
    
    // 创建控制区域
    QStackedWidget *controlStack = new QStackedWidget();
    controlStack->addWidget(videoControlWidget);
    controlStack->addWidget(cameraControlWidget);
    
    // 设置视频控制控件的对象名，以便应用样式
    videoControlWidget->setObjectName("videoControlWidget");
    
    // 连接模式切换信号
    QObject::connect(modeToggleButton, &QPushButton::clicked, [&isCameraMode, modeToggleButton, displayStack, controlStack, buttonWidget, cameraWidget]() {
        isCameraMode = !isCameraMode;
        if (isCameraMode) {
            modeToggleButton->setText("Switch to Video Mode");
            displayStack->setCurrentIndex(1); // 切换到相机
            controlStack->setCurrentIndex(1); // 切换到相机控制
            buttonWidget->hide(); // 隐藏视频按钮
            
            // 确保摄像头是开启的
            if (!cameraWidget->isCameraActive()) {
                cameraWidget->toggleCamera();
            }
        } else {
            modeToggleButton->setText("Switch to Camera Mode");
            displayStack->setCurrentIndex(0); // 切换到视频
            controlStack->setCurrentIndex(0); // 切换到视频控制
            buttonWidget->show(); // 显示视频按钮
            
            // 关闭摄像头以节省资源
            if (cameraWidget->isCameraActive()) {
                cameraWidget->toggleCamera();
            }
        }
    });
    
    // 添加全局键盘事件过滤器，实现快捷键支持
    class KeyboardEventFilter : public QObject {
    public:
        KeyboardEventFilter(ThePlayer *player, QPushButton *playButton, QPushButton *muteButton, QSlider *volumeSlider, 
                           QPushButton *fullScreenButton, QVideoWidget *videoWidget, int &savedVolume, 
                           QLabel *volumeFeedbackLabel, QTimer *volumeFeedbackTimer)
            : m_player(player), m_playButton(playButton), m_muteButton(muteButton), m_volumeSlider(volumeSlider),
              m_fullScreenButton(fullScreenButton), m_videoWidget(videoWidget), m_savedVolume(savedVolume),
              m_volumeFeedbackLabel(volumeFeedbackLabel), m_volumeFeedbackTimer(volumeFeedbackTimer) {}
    
    protected:
        bool eventFilter(QObject *obj, QEvent *event) override {
            if (event->type() == QEvent::KeyPress) {
                QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
                switch (keyEvent->key()) {
                    case Qt::Key_Space:
                        // 播放/暂停
                        if (m_player->state() == QMediaPlayer::PlayingState) {
                            m_player->pause();
                            m_playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
                        } else {
                            m_player->play();
                            m_playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPause));
                        }
                        return true;
                    case Qt::Key_M:
                        // 静音/取消静音 - 撤销操作功能
                        if (m_player->isMuted()) {
                            m_player->setMuted(false);
                            m_player->setVolume(m_savedVolume);
                            m_volumeSlider->setValue(m_savedVolume);
                            m_muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolume));
                            
                            // 显示音量恢复的反馈
                            m_volumeFeedbackLabel->setText(QString("%1%").arg(m_savedVolume));
                            QPoint globalPos = m_volumeSlider->mapToGlobal(QPoint(m_volumeSlider->width() * m_savedVolume / 100, 0));
                            int x = globalPos.x() - m_volumeFeedbackLabel->width() / 2;
                            int y = globalPos.y() - m_volumeFeedbackLabel->height() - 10;
                            m_volumeFeedbackLabel->move(x, y);
                            m_volumeFeedbackLabel->show();
                            m_volumeFeedbackTimer->start();
                        } else {
                            m_savedVolume = m_volumeSlider->value();
                            m_player->setMuted(true);
                            m_volumeSlider->setValue(0);
                            m_muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolumeMuted));
                            
                            // 显示静音的反馈
                            m_volumeFeedbackLabel->setText("Muted");
                            QPoint globalPos = m_volumeSlider->mapToGlobal(QPoint(0, 0));
                            int x = globalPos.x() - m_volumeFeedbackLabel->width() / 2;
                            int y = globalPos.y() - m_volumeFeedbackLabel->height() - 10;
                            m_volumeFeedbackLabel->move(x, y);
                            m_volumeFeedbackLabel->show();
                            m_volumeFeedbackTimer->start();
                        }
                        return true;
                    case Qt::Key_F:
                        // 全屏/退出全屏
                        if (m_videoWidget->isFullScreen()) {
                            m_videoWidget->showNormal();
                            m_fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarMaxButton));
                        } else {
                            m_videoWidget->showFullScreen();
                            m_fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarNormalButton));
                        }
                        return true;
                    case Qt::Key_Left:
                        // 后退5秒
                        m_player->setPosition(m_player->position() - 5000);
                        return true;
                    case Qt::Key_Right:
                        // 前进5秒
                        m_player->setPosition(m_player->position() + 5000);
                        return true;
                    case Qt::Key_Up:
                        // 音量增加5%
                        {
                            int newVolume = qMin(100, m_volumeSlider->value() + 5);
                            m_volumeSlider->setValue(newVolume);
                            m_player->setVolume(newVolume);
                            m_savedVolume = newVolume;
                        }
                        return true;
                    case Qt::Key_Down:
                        // 音量减少5%
                        {
                            int newVolume = qMax(0, m_volumeSlider->value() - 5);
                            m_volumeSlider->setValue(newVolume);
                            m_player->setVolume(newVolume);
                            m_savedVolume = newVolume;
                        }
                        return true;
                    default:
                        break;
                }
            }
            return QObject::eventFilter(obj, event);
        }
    
    private:
        ThePlayer *m_player;
        QPushButton *m_playButton;
        QPushButton *m_muteButton;
        QSlider *m_volumeSlider;
        QPushButton *m_fullScreenButton;
        QVideoWidget *m_videoWidget;
        int &m_savedVolume;
        QLabel *m_volumeFeedbackLabel;
        QTimer *m_volumeFeedbackTimer;
    };
    
    app.installEventFilter(new KeyboardEventFilter(player, playButton, muteButton, volumeSlider, 
                                                 fullScreenButton, videoWidget, savedVolume, 
                                                 volumeFeedbackLabel, volumeFeedbackTimer));
    
    // 添加组件到主布局
    mainLayout->addWidget(modeToggleButton);
    mainLayout->addWidget(displayStack);
    mainLayout->addWidget(controlStack);
    mainLayout->addWidget(buttonWidget);
    
    // 设置布局拉伸因子
    mainLayout->setStretch(1, 3);
    mainLayout->setStretch(2, 1);
    mainLayout->setStretch(3, 1);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    
    window.show();

    return app.exec();
}