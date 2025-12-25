#ifndef SYNCHRONIZER_H
#define SYNCHRONIZER_H

#include <QObject>
#include<QMutex>
class Synchronizer : public QObject {
    Q_OBJECT
public:
    enum SyncMode {
        SyncToAudio,
        SyncToVideo,
        SyncToExternal
    };

    Synchronizer(QObject *parent = nullptr);
    ~Synchronizer();

    void setSyncMode(SyncMode mode);
    void setAudioClock(double pts);
    void setVideoClock(double pts);
    double getAudioClock() const;
    double getVideoClock() const;
    double getMasterClock() const;
    void setTargetFps(int targetFps);
    int getTargetFps()const;
    // 外部时钟
    void setExternalClock(double clock);
    double getExternalClock() const;

    void setSpeed(double speed);

    double getCurrentClock()const;
    double getBaseTimePts()const;
private:
    SyncMode m_mode = SyncToAudio;
    double m_audioClock = 0.0;
    double m_videoClock = 0.0;
    double m_externalClock = 0.0;
    int m_targetFps;
    double base_pts_seconds=0.0;
    double m_speed =1.0;
    //double last_pts_seconds =0.0;
    mutable QMutex m_mutex;
};
#endif // SYNCHRONIZER_H
