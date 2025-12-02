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
#include "the_player.h"
#include "the_button.h"
#include "camerawidget.h"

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
    
    QObject::connect(progressSlider, &QSlider::sliderMoved, player, &QMediaPlayer::setPosition);
    
    QHBoxLayout *videoButtonLayout = new QHBoxLayout();
    
    QPushButton *previousButton = new QPushButton();
    previousButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaSkipBackward));
    QObject::connect(previousButton, &QPushButton::clicked, player, &ThePlayer::playPrevious);
    
    QPushButton *playButton = new QPushButton();
    playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
    playButton->setFixedSize(32, 32);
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
    QObject::connect(nextButton, &QPushButton::clicked, player, &ThePlayer::playNext);
    
    QObject::connect(player, &QMediaPlayer::stateChanged, [playButton](QMediaPlayer::State state) {
        if (state == QMediaPlayer::PlayingState) {
            playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPause));
        } else {
            playButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaPlay));
        }
    });
    
    QPushButton *playModeButton = new QPushButton("Play Mode: Normal");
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
    QObject::connect(speedButton, &QPushButton::clicked, [player, speedButton]() {
        int currentSpeed = player->getPlaybackSpeed();
        int nextSpeed;
        QString speedText;
        
        switch (currentSpeed) {
            case Speed1_0x:
                nextSpeed = Speed1_5x;
                speedText = "Speed: 1.5x";
                break;
            case Speed1_5x:
                nextSpeed = Speed2_0x;
                speedText = "Speed: 2.0x";
                break;
            case Speed2_0x:
                nextSpeed = Speed0_5x;
                speedText = "Speed: 0.5x";
                break;
            case Speed0_5x:
                nextSpeed = Speed1_0x;
                speedText = "Speed: 1.0x";
                break;
            default:
                nextSpeed = Speed1_0x;
                speedText = "Speed: 1.0x";
                break;
        }
        
        player->setPlaybackSpeed(nextSpeed);
        speedButton->setText(speedText);
    });
    
    QPushButton *favoriteButton = new QPushButton("Favorite");
    favoriteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaSeekForward));
    
    // 定义更新收藏按钮状态的函数
    auto updateFavoriteButton = [player, favoriteButton]() {
        if (player->getCurrentVideo()) {
            if (player->isFavorite(player->getCurrentVideo())) {
                favoriteButton->setText("Unfavorite");
                favoriteButton->setStyleSheet("color: gold;");
                favoriteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_CommandLink));
            } else {
                favoriteButton->setText("Favorite");
                favoriteButton->setStyleSheet("");
                favoriteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaSeekForward));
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
    QObject::connect(infoButton, &QPushButton::clicked, [player]() {
        if (player->getCurrentVideo()) {
            QString info = player->getVideoInfo(player->getCurrentVideo());
            QMessageBox::information(nullptr, "Video Info", info);
        }
    });
    
    QPushButton *favoritesListViewButton = new QPushButton("Favorites List");
    favoritesListViewButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_CommandLink));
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
    player->setVolume(50);
    QObject::connect(volumeSlider, &QSlider::valueChanged, player, &QMediaPlayer::setVolume);
    
    QPushButton *muteButton = new QPushButton();
    muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolume));
    QObject::connect(muteButton, &QPushButton::clicked, [player, muteButton, volumeSlider]() {
        if (player->isMuted()) {
            player->setMuted(false);
            muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolume));
        } else {
            player->setMuted(true);
            muteButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_MediaVolumeMuted));
        }
    });
    
    QPushButton *fullScreenButton = new QPushButton();
    fullScreenButton->setIcon(QApplication::style()->standardIcon(QStyle::SP_TitleBarMaxButton));
    QObject::connect(fullScreenButton, &QPushButton::clicked, [videoWidget, cameraWidget, isCameraMode]() {
        if (!isCameraMode) {
            if (videoWidget->isFullScreen()) {
                videoWidget->showNormal();
            } else {
                videoWidget->showFullScreen();
            }
        } else {
            if (cameraWidget->isFullScreen()) {
                cameraWidget->showNormal();
            } else {
                cameraWidget->showFullScreen();
            }
        }
    });
    
    videoButtonLayout->addWidget(previousButton);
    videoButtonLayout->addWidget(playButton);
    videoButtonLayout->addWidget(nextButton);
    videoButtonLayout->addWidget(playModeButton);
    videoButtonLayout->addWidget(speedButton);
    videoButtonLayout->addWidget(favoriteButton);
    videoButtonLayout->addWidget(infoButton);
    videoButtonLayout->addWidget(favoritesListViewButton);
    
    videoButtonLayout->addWidget(volumeLabel);
    videoButtonLayout->addWidget(volumeSlider);
    videoButtonLayout->addWidget(muteButton);
    videoButtonLayout->addWidget(fullScreenButton);
    
    videoControlLayout->addLayout(progressLayout);
    videoControlLayout->addLayout(videoButtonLayout);
    
    // 创建相机控制界面
    QWidget *cameraControlWidget = new QWidget();
    QHBoxLayout *cameraControlLayout = new QHBoxLayout();
    cameraControlWidget->setLayout(cameraControlLayout);
    
    QPushButton *capturePhotoButton = new QPushButton("Capture Photo");
    QPushButton *startRecordingButton = new QPushButton("Start Recording");
    QPushButton *stopRecordingButton = new QPushButton("Stop Recording");
    
    // 初始状态：停止按钮禁用
    stopRecordingButton->setEnabled(false);
    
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
    
    QPushButton *toggleCameraButton = new QPushButton("Toggle Camera");
    QObject::connect(toggleCameraButton, &QPushButton::clicked, cameraWidget, &CameraWidget::toggleCamera);
    
    cameraControlLayout->addWidget(capturePhotoButton);
    cameraControlLayout->addWidget(startRecordingButton);
    cameraControlLayout->addWidget(stopRecordingButton);
    cameraControlLayout->addWidget(toggleCameraButton);
    
    // 创建主窗口布局
    QWidget window;
    QVBoxLayout *mainLayout = new QVBoxLayout();
    window.setLayout(mainLayout);
    window.setWindowTitle("tomeo");
    window.setMinimumSize(800, 680);
    
    // 创建视频/相机显示区域
    QStackedWidget *displayStack = new QStackedWidget();
    displayStack->addWidget(videoWidget);
    displayStack->addWidget(cameraWidget);
    
    // 创建控制区域
    QStackedWidget *controlStack = new QStackedWidget();
    controlStack->addWidget(videoControlWidget);
    controlStack->addWidget(cameraControlWidget);
    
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
    
    // 添加组件到主布局
    mainLayout->addWidget(modeToggleButton);
    mainLayout->addWidget(displayStack);
    mainLayout->addWidget(controlStack);
    mainLayout->addWidget(buttonWidget);
    
    // 设置布局拉伸因子
    mainLayout->setStretch(1, 3);
    mainLayout->setStretch(2, 1);
    mainLayout->setStretch(3, 1);
    
    window.show();

    return app.exec();
}