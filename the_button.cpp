#include "the_button.h"

void TheButton::init(TheButtonInfo* i) {
    setIcon( *(i->icon) );
    info =  i;
    // 设置固定大小，确保所有视频按钮大小一致
    setFixedSize(220, 130);
    // 设置统一的样式
    setStyleSheet(R"(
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
    )");
}

void TheButton::clicked() {
    emit jumpTo(info);
}