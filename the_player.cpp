#include "the_player.h"
#include <QDebug>
#include <random>
#include <algorithm>
#include <QFileInfo>
#include <QDateTime>

void ThePlayer::setContent(std::vector<TheButton*>* b, std::vector<TheButtonInfo*>* i) {
    buttons = b;
    infos = i;
    if (buttons->size() > 0 && buttons->at(0)->info) {
        jumpTo(buttons->at(0)->info);
    }
    setPlaybackSpeed(Speed1_0x);
}

void ThePlayer::setPlayMode(PlayMode mode) {
    this->currentMode = mode;
}

void ThePlayer::setShuffleEnabled(bool enabled) {
    this->isShuffleEnabled = enabled;
}

void ThePlayer::setPlaybackSpeed(int speed) {
    this->playbackSpeed = speed;
    setPlaybackRate(speed / 100.0);
    qDebug() << "Set playback speed: " << (speed / 100.0) << "x";
}

void ThePlayer::toggleFavorite() {
    if (!currentVideo) return;
    
    auto it = std::find(favorites.begin(), favorites.end(), currentVideo);
    if (it != favorites.end()) {
        favorites.erase(it);
        qDebug() << "Video removed from favorites";
    } else {
        favorites.push_back(currentVideo);
        qDebug() << "Video added to favorites";
    }
}

bool ThePlayer::isFavorite(TheButtonInfo* info) const {
    return std::find(favorites.begin(), favorites.end(), info) != favorites.end();
}



QString ThePlayer::getVideoInfo(TheButtonInfo* info) const {
    if (!info || !info->url) return "Invalid video info";
    
    QFileInfo fileInfo(info->url->toLocalFile());
    QString infoStr;
    
    infoStr += "Filename: " + fileInfo.fileName() + "\n";
    infoStr += "Size: " + QString::number(fileInfo.size() / (1024.0 * 1024.0), 'f', 2) + " MB\n";
    infoStr += "Path: " + fileInfo.absoluteFilePath() + "\n";
    infoStr += "Created: " + fileInfo.birthTime().toString() + "\n";
    infoStr += "Favorite: ";
    infoStr += (isFavorite(info) ? "Yes" : "No");
    
    return infoStr;
}

void ThePlayer::addToHistory(TheButtonInfo* info) {
    if (!info) return;
    
    auto it = std::find(history.begin(), history.end(), info);
    if (it != history.end()) {
        history.erase(it);
    }
    
    history.insert(history.begin(), info);
    
    if (history.size() > static_cast<size_t>(maxHistorySize)) {
        history.erase(history.begin() + maxHistorySize, history.end());
    }
}

void ThePlayer::clearHistory() {
    history.clear();
    qDebug() << "History cleared";
}

void ThePlayer::toggleFavoritesView() {
    isFavoritesView = !isFavoritesView;
    updateButtonsForCurrentView();
    qDebug() << "Favorites view toggled to:" << isFavoritesView;
}

void ThePlayer::updateButtonsForCurrentView() {
    if (!buttons || !infos) return;
    
    // 确定当前要显示的视频列表
    std::vector<TheButtonInfo*>* videosToShow = infos;
    if (isFavoritesView) {
        // 创建一个临时向量，包含收藏的视频
        static std::vector<TheButtonInfo*> tempFavorites;
        tempFavorites.clear();
        for (auto info : *infos) {
            if (isFavorite(info)) {
                tempFavorites.push_back(info);
            }
        }
        videosToShow = &tempFavorites;
    }
    
    // 更新按钮
    if (videosToShow->size() > 0) {
        for (size_t i = 0; i < buttons->size(); i++) {
            TheButton* b = (*buttons)[i];
            TheButtonInfo* info = (*videosToShow)[i % videosToShow->size()];
            b->init(info);
            
            // 更新按钮样式
            if (info == currentVideo) {
                QString style = "border: 2px solid blue; background-color: #e0e0ff;";
                if (isFavorite(info)) {
                    style += " color: gold;";
                }
                b->setStyleSheet(style);
            } else {
                if (isFavorite(info)) {
                    b->setStyleSheet("color: gold;");
                } else {
                    b->setStyleSheet("");
                }
            }
        }
    }
    
    // 发出信号通知UI更新
    emit currentVideoChanged();
}

void ThePlayer::shuffle() {
    updateCount++;
    if (updateCount % 3 != 0) return;
    
    if (!this->isShuffleEnabled) return;

    if (buttons->size() > 0) {
        // 确定当前要显示的视频列表
        std::vector<TheButtonInfo*>* videosToShow = infos;
        std::vector<TheButtonInfo*> tempFavorites;
        
        if (isFavoritesView) {
            // 创建一个临时向量，包含收藏的视频
            tempFavorites.clear();
            for (auto info : *infos) {
                if (isFavorite(info)) {
                    tempFavorites.push_back(info);
                }
            }
            videosToShow = &tempFavorites;
        }
        
        if (videosToShow->size() > 0) {
            int r = rand() % buttons->size();
            TheButton* b = (*buttons)[r];
            if (b->info != NULL && b->info != this->currentVideo) {
                TheButtonInfo* newInfo = (*videosToShow)[rand() % videosToShow->size()];
                b->init(newInfo);
                
                // 更新按钮样式
                if (isFavorite(newInfo)) {
                    b->setStyleSheet("color: gold;");
                } else {
                    b->setStyleSheet("");
                }
            }
        }
    }
}

void ThePlayer::playStateChanged(QMediaPlayer::State ms) {
    switch (ms) {
        case QMediaPlayer::State::StoppedState:
            play();
            break;
    default:
        break;
    }
}

void ThePlayer::mediaStatusChanged(QMediaPlayer::MediaStatus status) {
    if (status == QMediaPlayer::EndOfMedia) {
        // 直接调用playNext，它会根据当前视图模式决定播放行为
        switch (this->currentMode) {
            case Loop:
                setPosition(0);
                play();
                break;
            case Shuffle:
            case Normal:
                playNext();
                break;
        }
    }
}

void ThePlayer::jumpTo(TheButtonInfo* button) {
    if (!button) return;
    
    this->currentVideo = button;
    
    // 发出视频切换信号，通知UI更新收藏按钮状态
    emit currentVideoChanged();
    
    setMedia(QMediaContent(*button->url));
    play();
    
    addToHistory(button);
    
    // 如果直接点击视频按钮跳转，不是从收藏夹播放，重置收藏夹播放标志
    isPlayingFromFavorites = false;
    
    for (TheButton* b : *buttons) {
        if (b->info == button) {
            QString style = "border: 2px solid blue; background-color: #e0e0ff;";
            if (isFavorite(button)) {
                style += " color: gold;";
            }
            b->setStyleSheet(style);
        } else {
            if (isFavorite(b->info)) {
                b->setStyleSheet("color: gold;");
            } else {
                b->setStyleSheet("");
            }
        }
    }
}

void ThePlayer::playNext() {
    if (infos->size() == 0) return;
    
    if (this->currentMode == Shuffle) {
        // 确定当前要显示的视频列表
        std::vector<TheButtonInfo*>* videosToShow = infos;
        std::vector<TheButtonInfo*> tempFavorites;
        
        if (isFavoritesView) {
            // 创建一个临时向量，包含收藏的视频
            tempFavorites.clear();
            for (auto info : *infos) {
                if (isFavorite(info)) {
                    tempFavorites.push_back(info);
                }
            }
            videosToShow = &tempFavorites;
        }
        
        if (videosToShow->size() > 0) {
            int randomIndex = rand() % videosToShow->size();
            jumpTo((*videosToShow)[randomIndex]);
        }
    } else {
        // 确定当前要显示的视频列表
        std::vector<TheButtonInfo*>* videosToShow = infos;
        std::vector<TheButtonInfo*> tempFavorites;
        
        if (isFavoritesView) {
            // 创建一个临时向量，包含收藏的视频
            tempFavorites.clear();
            for (auto info : *infos) {
                if (isFavorite(info)) {
                    tempFavorites.push_back(info);
                }
            }
            videosToShow = &tempFavorites;
        }
        
        if (videosToShow->size() > 0) {
            if (this->currentVideo) {
                // 查找当前视频在视频列表中的索引
                for (size_t i = 0; i < videosToShow->size(); i++) {
                    if ((*videosToShow)[i] == this->currentVideo) {
                        size_t nextIndex = (i + 1) % videosToShow->size();
                        jumpTo((*videosToShow)[nextIndex]);
                        return;
                    }
                }
            }
            // 如果找不到当前视频，或者当前视频为空，播放第一个视频
            jumpTo((*videosToShow)[0]);
        }
    }
}

void ThePlayer::errorOccurred(QMediaPlayer::Error error) {
    qDebug() << "Error occurred while playing video: " << errorString() << Qt::endl;
    
    // 如果发生错误，尝试播放下一个视频
    if (error != QMediaPlayer::NoError) {
        playNext();
    }
}

void ThePlayer::playPrevious() {
    if (infos->size() == 0) return;
    
    if (this->currentMode == Shuffle) {
        // 确定当前要显示的视频列表
        std::vector<TheButtonInfo*>* videosToShow = infos;
        std::vector<TheButtonInfo*> tempFavorites;
        
        if (isFavoritesView) {
            // 创建一个临时向量，包含收藏的视频
            tempFavorites.clear();
            for (auto info : *infos) {
                if (isFavorite(info)) {
                    tempFavorites.push_back(info);
                }
            }
            videosToShow = &tempFavorites;
        }
        
        if (videosToShow->size() > 0) {
            int randomIndex = rand() % videosToShow->size();
            jumpTo((*videosToShow)[randomIndex]);
        }
    } else {
        // 确定当前要显示的视频列表
        std::vector<TheButtonInfo*>* videosToShow = infos;
        std::vector<TheButtonInfo*> tempFavorites;
        
        if (isFavoritesView) {
            // 创建一个临时向量，包含收藏的视频
            tempFavorites.clear();
            for (auto info : *infos) {
                if (isFavorite(info)) {
                    tempFavorites.push_back(info);
                }
            }
            videosToShow = &tempFavorites;
        }
        
        if (videosToShow->size() > 0) {
            if (this->currentVideo) {
                // 查找当前视频在视频列表中的索引
                for (size_t i = 0; i < videosToShow->size(); i++) {
                    if ((*videosToShow)[i] == this->currentVideo) {
                        size_t prevIndex = (i > 0) ? i - 1 : videosToShow->size() - 1;
                        jumpTo((*videosToShow)[prevIndex]);
                        return;
                    }
                }
            }
            // 如果找不到当前视频，或者当前视频为空，播放最后一个视频
            jumpTo((*videosToShow)[videosToShow->size() - 1]);
        }
    }
}