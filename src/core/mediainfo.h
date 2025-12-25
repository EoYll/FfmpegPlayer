#ifndef MEDIAINFO_H
#define MEDIAINFO_H

#include "libavcodec/codec_par.h"
#include <QObject>

class MediaInfo : public QObject
{
    Q_OBJECT
public:
    explicit MediaInfo(QObject *parent = nullptr);

    AVCodecParameters* videoStreamParameters();
    AVCodecParameters* audioStreamParameters();
    void setVideoStreamParameters(AVCodecParameters*param);
    void setAudioStreamParameters(AVCodecParameters*param);

    QString videoCodec;                // 视频编码格式，默认空字符串
    int videoWidth = 0;                // 视频宽度（像素），默认0表示未知
    int videoHeight = 0;               // 视频高度（像素），默认0表示未知
    int64_t videoBitrate = 0;          // 视频比特率（bps），默认0
    AVRational frameRate = {0, 1};     // 帧率，默认0/1避免除零错误
    QString pixelFormat;               // 像素格式描述，默认空字符串
    QString sampleAspectRatio;         // 采样宽高比描述，默认空字符串
    int videoProfile = -1;             // 编码档次，-1表示未知
    int videoLevel = -1;               // 编码级别，-1表示未知
    double videoDuration = 0.0;        // 视频流时长（秒），默认0.0
    AVRational videoTimeBase = {0, 1}; // 视频流时间基，默认0/1

    // --- 音频信息 ---
    QString audioCodec;                // 音频编码格式，默认空字符串
    int sampleRate = 0;                // 采样率（Hz），默认0
    int channels = 0;                  // 通道数，默认0
    QString channelLayout;             // 通道布局描述，默认空字符串
    AVSampleFormat sampleFormat = AV_SAMPLE_FMT_NONE; // 采样格式，默认无格式
    int64_t audioBitrate = 0;          // 音频比特率（bps），默认0
    double audioDuration = 0.0;        // 音频流时长（秒），默认0.0
    AVRational audioTimeBase = {0, 1}; // 音频流时间基，默认0/1

    // --- 文件信息 ---
    QString containerFormat;           // 容器格式，默认空字符串
    double totalDuration = 0.0;        // 文件总时长（秒），默认0.0
    int64_t totalBitrate = 0;          // 文件总比特率（bps），默认0


    // 工具方法
    bool hasVideo() const;
    bool hasAudio() const;

    QString getResolution() const;

    QString getDurationString() const;
signals:
private:
    AVCodecParameters* m_videoStreamParameters;
    AVCodecParameters* m_audioStreamParameters;
};

#endif // MEDIAINFO_H
