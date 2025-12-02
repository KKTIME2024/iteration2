#ifndef CW2_THE_BUTTON_H
#define CW2_THE_BUTTON_H

#include <QPushButton>
#include <QUrl>

class TheButtonInfo {
public:
    QUrl* url;
    QIcon* icon;

    TheButtonInfo ( QUrl* url, QIcon* icon) : url (url), icon (icon) {}
};

class TheButton : public QPushButton {
    Q_OBJECT

public:
    TheButtonInfo* info;
    bool isFavorite;

     TheButton(QWidget *parent) :  QPushButton(parent), 
                                  info(nullptr), 
                                  isFavorite(false) {
         setIconSize(QSize(200,110));
         connect(this, &QPushButton::released, this, &TheButton::clicked);
    }

    void init(TheButtonInfo* i);
    
    void setFavorite(bool favorite) {
        isFavorite = favorite;
        // 保留原有样式，只添加或移除收藏相关样式
        QString baseStyle = R"(
            QPushButton {
                border: 2px solid #4a90e2;
                border-radius: 8px;
                background-color: rgba(26, 26, 26, 0.9);
                padding: 5px;
                color: #ffffff;
                font-size: 12px;
            }
            QPushButton:hover {
                background-color: rgba(74, 144, 226, 0.8);
                border-color: #5aa0f2;
            }
            QPushButton:pressed {
                background-color: rgba(84, 154, 236, 0.9);
            }
        )";
        if (isFavorite) {
            setStyleSheet(baseStyle + " QPushButton { color: gold; border-color: gold; }");
        } else {
            setStyleSheet(baseStyle);
        }
    }

private slots:
    void clicked();

signals:
    void jumpTo(TheButtonInfo*);

};

#endif //CW2_THE_BUTTON_H