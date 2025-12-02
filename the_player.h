#ifndef CW2_THE_PLAYER_H
#define CW2_THE_PLAYER_H

#include <QApplication>
#include <QMediaPlayer>
#include "the_button.h"
#include <vector>
#include <QTimer>
#include <QTime>

enum PlayMode {
    Normal,
    Shuffle,
    Loop
};

enum PlaybackSpeed {
    Speed0_5x = 50,
    Speed1_0x = 100,
    Speed1_5x = 150,
    Speed2_0x = 200
};

class ThePlayer : public QMediaPlayer {

Q_OBJECT

private:
    std::vector<TheButtonInfo*>* infos;
    std::vector<TheButton*>* buttons;
    QTimer* mTimer;
    long updateCount;
    PlayMode currentMode;
    TheButtonInfo* currentVideo;
    bool isShuffleEnabled;
    bool isPlayingFromFavorites;
    bool isFavoritesView;
    std::vector<TheButtonInfo*> favorites;
    std::vector<TheButtonInfo*> history;
    int playbackSpeed;
    int maxHistorySize;

public:
    ThePlayer() : QMediaPlayer(nullptr), 
                 infos(nullptr), 
                 buttons(nullptr), 
                 mTimer(nullptr), 
                 updateCount(0), 
                 currentMode(Normal), 
                 currentVideo(nullptr), 
                 isShuffleEnabled(true), 
                 isPlayingFromFavorites(false), 
                 isFavoritesView(false), 
                 playbackSpeed(Speed1_0x), 
                 maxHistorySize(20) {
        setVolume(50);
        connect(this, &QMediaPlayer::stateChanged, this, &ThePlayer::playStateChanged);
        connect(this, &QMediaPlayer::mediaStatusChanged, this, &ThePlayer::mediaStatusChanged);
        connect(this, QOverload<QMediaPlayer::Error>::of(&QMediaPlayer::error), this, &ThePlayer::errorOccurred);

        mTimer = new QTimer(nullptr);
        mTimer->setInterval(1000);
        mTimer->start();
        connect(mTimer, &QTimer::timeout, this, &ThePlayer::shuffle);
    }

    void setContent(std::vector<TheButton*>* b, std::vector<TheButtonInfo*>* i);
    
    void setPlayMode(PlayMode mode);
    
    PlayMode getPlayMode() const { return currentMode; }
    
    void setShuffleEnabled(bool enabled);
    
    void setPlaybackSpeed(int speed);
    
    int getPlaybackSpeed() const { return playbackSpeed; }
    
    void toggleFavorite();
    
    bool isFavorite(TheButtonInfo* info) const;
    
    // 收藏视图相关方法
    bool isInFavoritesView() const { return isFavoritesView; }
    void toggleFavoritesView();
    void updateButtonsForCurrentView();
    
    QString getVideoInfo(TheButtonInfo* info) const;
    
    void addToHistory(TheButtonInfo* info);
    
    void clearHistory();
    
    std::vector<TheButtonInfo*> getHistory() const { return history; }
    
    TheButtonInfo* getCurrentVideo() const { return currentVideo; }

signals:
    void currentVideoChanged();

private slots:
    void shuffle();
    void playStateChanged(QMediaPlayer::State ms);
    void mediaStatusChanged(QMediaPlayer::MediaStatus status);
    void errorOccurred(QMediaPlayer::Error error);

public slots:
    void jumpTo(TheButtonInfo* button);
    void playNext();
    void playPrevious();
};

#endif //CW2_THE_PLAYER_H