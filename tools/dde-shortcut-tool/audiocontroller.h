#ifndef AUDIOCONTROLLER_H
#define AUDIOCONTROLLER_H

#include "basecontroller.h"

class QDBusInterface;

class AudioController : public BaseController 
{
    Q_OBJECT

public:
    explicit AudioController(QObject *parent = nullptr);
    ~AudioController() override;

    // BaseController interface
    QString name() const override { return "audio"; }
    QStringList supportedActions() const override;
    bool execute(const QString &action) override;
    QString actionHelp(const QString &action) const override;

    // 音频控制方法
    bool toggleSinkMute();
    bool toggleSourceMute();
    bool changeSinkVolume(bool raised);

private:
    void showOSD(const QString &signal);

    // 辅助函数：获取默认音频设备
    QString getDefaultSinkPath();
    QString getDefaultSourcePath();

    QDBusInterface *m_audioInterface;
};

#endif // AUDIOCONTROLLER_H
