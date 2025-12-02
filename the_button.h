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
        if (isFavorite) {
            setStyleSheet("color: gold;");
        } else {
            setStyleSheet("");
        }
    }

private slots:
    void clicked();

signals:
    void jumpTo(TheButtonInfo*);

};

#endif //CW2_THE_BUTTON_H