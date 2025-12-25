#ifndef PLAYERENGINE_H
#define PLAYERENGINE_H

#include <QObject>
#include<qstring.h>
#include<QUrl>
#include<qdebug.h>
#include <queue>


#include"demuxer.h"
#include"videodecoder.h"
#include"audiodecoder.h"
#include"videorenderer.h"
#include"audiooutput.h"
#include"synchronizer.h"
#include"mediainfo.h"

class PlayerEngine : public QObject
{
    Q_OBJECT
    // 属性，供QML绑定
    Q_PROPERTY(PlayerState state READ state NOTIFY stateChanged)

    //Q_PROPERTY(QObject name READ name WRITE setName NOTIFY nameChanged FINAL)
   // Q_PROPERTY(bool muted READ isMuted WRITE setMuted NOTIFY mutedChanged)
   // Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    // 媒体信息
    Q_PROPERTY(MediaInfo* mediaInfo READ mediaInfo NOTIFY mediaChanged)
    //Q_PROPERTY(QVideoSink*  READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged )
    Q_PROPERTY(VideoRenderer* videoRenderer READ videoRenderer NOTIFY videoRendererChanged)
    //音视频输出

public:
    explicit PlayerEngine(QObject *parent = nullptr);
    ~PlayerEngine();
    enum PlayerState {
        StoppedState,
        PlayingState,
        PausedState,
        FadingInState,
        FadingOutState
    };
    PlayerState state() const;
    MediaInfo* mediaInfo()const;
    qint64 position()const;
    qint64 duration()const;
    //QVideoSink* videoSink()const;
    AudioOutput*audioOutput()const;
    VideoRenderer* videoRenderer()const;
    void open(const QUrl& url);
    void play();
    void pause();
    void stop();
    void seek(qint64 position);

    void queueClear();
    Q_INVOKABLE void setVideoSink(QVideoSink* videoSink);
    void setSpeed(double speed);


signals:
    void stateChanged(PlayerState state);
    void mediaChanged();
    void positionChanged(qint64 position);
    void durationChanged(qint64 duration);
    void videoRendererChanged();
    void showInformation(QString info);
private slots:
    void onDemuxerFinished();
    void onVideoFrameReady(const VideoFrame& frame);
    void onAudioFrameReady(const AudioFrame& frame);
    void onAudioStateChanged();
    void onAudioClockUpdated();
    void onAudioError();
    void frameReady(QVideoFrame vf, double);

    void readFrame();
private:

    // 内部方法
    void startDemuxing();
    void startDecoding();
    bool initDemuxer();
    bool initAudioDecoder();
    bool initVideoDecoder();
    bool initAudioOutput();
    bool initVideoOutput();
    // 组件
    Demuxer* m_demuxer = nullptr;
    MediaInfo* m_mediaInfo = nullptr;
    VideoDecoder* m_videoDecoder = nullptr;
    AudioDecoder* m_audioDecoder = nullptr;
    VideoRenderer* m_videoRenderer = nullptr;
    AudioOutput* m_audioOutput = nullptr;
    std::shared_ptr<PacketQueue<AVPacket>> m_videoPacketQueue = nullptr;
    std::shared_ptr<PacketQueue<AVPacket>> m_audioPacketQueue = nullptr;
    std::shared_ptr<FrameQueue<VideoFrame>> m_videoFrameQueue = nullptr;
    std::shared_ptr<FrameQueue<AudioFrame>> m_audioFrameQueue = nullptr;
    QThread * m_demuxerThread = nullptr;
    QThread * m_videoDecoderThread = nullptr;
    QThread * m_audioDecoderThread = nullptr;
    QThread * m_videoRendererThread = nullptr;
    QThread * m_audioOutputThread = nullptr;
    Synchronizer* m_synchronizer = nullptr;
    QVideoSink *m_videoSink=nullptr;
    // 状态
    PlayerState m_state;
    qint64 m_position;
    qint64 m_duration;

    QString m_url;
    bool isVideoInited = false;
    bool isAudioInited = false;
    bool m_isSeeking = false;
    int audioFrameSize = 5;
    int videoFrameSize = 10;
    bool isNetworkStream;
    QTimer* avgFpsTimer =nullptr;
    std::queue<QVideoFrame>videoFrameQueue;
};

#endif // PLAYERENGINE_H
