#ifndef DEVICEINFOHELPER_H
#define DEVICEINFOHELPER_H

#include <QStringList>
#include <QRect>
#include <QComboBox>

class DeviceInfoHelper
{
public:
    static QList<QRect> getScreenRects();
    static QRect getScreenRect(int screenIndex = -1);
    static QStringList getScreenInfo();
    static QString getScreenUrl(const QString &url);
    static void checkSize(int &width, int &height);
    static QString getResolution(int width, int height);
    static QString getResolution(const QString &resolution);
    static QStringList getSizes(const QString &size);
    static void checkRect(int screenIndex, QString &resolution, int &offsetX, int &offsetY);
    static void checkOption(const QString &option, QString &format, QString &resolution, int &minFps, int &maxFps);
    static QStringList getOptions(const QString &audioDevice, const QString &videoDevice);
    static QString getOptionUrl(const QString &audioDevice, const QString &videoDevice, const QString &titleDevice, const QString &option);
    static QStringList getDeviceFormat(const QString &url);
    static QStringList getDeviceResolution(const QString &url, const QString &format);
    static QStringList getDeviceFrameRate(const QString &url, const QString &format, const QString &resolution);
    static QStringList getAudioDevices();
    static QStringList getVideoDevices();
    static QStringList getVideoDevices2();
    static void getInputDevices(QStringList &audioDevices, QStringList &videoDevices, bool screen = true);
    static QString getDeviceUrl(const QString &audioDevice, const QString &videoDevice, const QString &titleDevice = "");
    static void initInputDevices(QComboBox *cboxAudioDevice, QComboBox *cboxVideoDevice, QComboBox *cboxTitleDevice = nullptr, bool none = false, bool screen = true);
    static void initInputOptions(QComboBox *cboxAudioDevice, QComboBox *cboxVideoDevice, QComboBox *cboxDeviceOption);
    static void setPara(const QStringList &list, int count, int index, int &para);
    static void setPara(const QStringList &list, int count, int index, float &para);
    static void setPara(const QStringList &list, int count, int index, QString &para);
    static void getDevicePara(const QString &url, QString &resolution, int &frameRate, QString &codecName);
    static void getDevicePara(const QString &url, QString &resolution, int &frameRate, QString &codecName, int &offsetX, int &offsetY, float &encodeVideoRatio, QString &encodeVideoScale);

private:
    static void getDeviceOption(const QString &url);
    static QStringList getDeviceOption2(const QString &url);
    static QStringList deviceOption;
};

#endif // DEVICEINFOHELPER_H