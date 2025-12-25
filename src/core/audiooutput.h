#ifndef AUDIOOUTPUT_H
#define AUDIOOUTPUT_H

#include <QObject>
#include<QtMultimedia/QAudioSink>
#include"audioframe.h"
#include"framequeue.h"
#include"synchronizer.h"
#include <qthread.h>
#include<QtMultimedia/QMediaDevices>
#include<QtMultimedia/QAudioDevice>
#include<QtMultimedia/QAudioFormat>
#include<QtMultimedia/QAudioOutput>
#include<QtMultimedia/QAudioFrame>
#include<qtimer.h>
#include<QIODevice>
#include <memory>
#include<QAtomicInteger>
extern "C" {
#include <libavcodec/avcodec.h>    // 编解码核心库（最常用）
#include <libavformat/avformat.h>  // 格式处理核心库
#include <libavutil/avutil.h>      // 工具函数库
#include <libswscale/swscale.h>    // 图像缩放和色彩转换
#include <libavfilter/avfilter.h>  // 滤镜处理
#include <libavdevice/avdevice.h>  // 设备输入输出
#include <sonic.h>
}

class AudioOutput : public QObject
{
    Q_OBJECT
public:
    AudioOutput( QObject *parent = nullptr);
    ~AudioOutput();
    // 初始化音频输出
    bool init(int sampleRate, int channels, AVSampleFormat ffmpegFormat);

    // 设置帧队列
    void setFrameQueue(std::shared_ptr<FrameQueue<AudioFrame>> queue);

    // 设置同步器
    void setSynchronizer(Synchronizer *sync);
    //设置bit率
    void setBitrate(int64_t audioBitrate);
    // 控制方法
    void play();
    void stop();
    void pause();
    // 设置播放速度
    bool setSpeed(double speed);
    double getSpeed() const;
    // 音量控制
    void setVolume(float volume);
    float volume() const;
    // 获取状态
    bool isPlaying() const;
    bool isPaused() const;
    bool isStopped()const;
    // 获取音频信息
    int sampleRate() const { return m_format.sampleRate(); }
    int channelCount() const { return m_format.channelCount(); }
    QAudioFormat::SampleFormat sampleFormat() const {
        return m_format.sampleFormat(); }
    void testAudioOutput();
    void printAudioFormatInfo();
    QAtomicInteger<bool> m_abort{false};
// protected:
//     void run() override;
signals:
    void audioClockUpdated(double pts);
    void stateChanged(QAudio::State state);
    void errorOccurred(QAudio::Error error);
    void playEnd();
    void finished();
    void stopped();
private slots:
    void onAudioNotify();
    void onAudioSinkStateChanged(QAudio::State state);
    void handleStateChanged(QAudio::State state);
    void handleErrorOccurred(QAudio::Error error);
    void fillAudioBuffer();
private:
    // 转换FFmpeg格式到Qt格式
    QAudioFormat::SampleFormat convertToQtFormat(AVSampleFormat ffmpegFormat);
    // 计算需要填充的字节数
    qint64 calculateBytesToWrite();
    // 音频设备回调
    void audioDataRequested();
    // 从帧队列读取数据
    qint64 readFromQueue(QByteArray& buffer, qint64 maxBytes);
    // 填充静音
    void fillSilence(char* buffer, qint64 bytes);

    bool generateAudioData();

    void cleanup();
    void setupConnections();
    void cleanupSonicProcessor();
private:
    // Sonic 处理器
    class SonicProcessor {
    public:
        SonicProcessor(int sampleRate, int channels);
        ~SonicProcessor();

        bool setSpeed(double speed);
        bool setPitch(double pitch);  // 可选：保持音调
        bool setRate(double rate);    // 可选：设置播放速率

        // 处理音频帧
        int processFrame(const short* input, int inputSamples,
                         short* output, int outputCapacity);

        // 获取内部缓冲区状态
        int samplesAvailable() const;
        sonicStream stream = nullptr;
    private:

        int sampleRate = 0;
        int channels = 0;
    };
    std::shared_ptr<FrameQueue<AudioFrame>> m_frameQueue = nullptr;
    // Sonic 处理器
    std::unique_ptr<SonicProcessor> m_sonicProcessor = nullptr;
    std::shared_ptr<AudioFrame> m_partialFrame;
    int m_partialFrameOffset;
    int64_t m_audioBitrate;
    Synchronizer* m_sync = nullptr;
    QAudioSink* m_audioSink = nullptr;
    QIODevice* m_audioIO = nullptr;


    QAudioFormat m_format;
    QAudioDevice m_device;

    QTimer* m_fillTimer = nullptr;
    //QElapsedTimer m_clockTimer;

    // 音频时钟相关
    double m_currentPts = 0.0;
    qint64 m_bytesWritten = 0;
    qint64 m_totalBytesProcessed = 0;

    // 控制状态
    bool m_paused = false;
    bool m_stopped = true;
    float m_volume = 1.0f;
    double m_currentSpeed = 1.0;
    float m_speed = 1.0;
    float m_pitch = 1.0;
    float m_rate = 1.0;

    int m_lastSampleRate = 0;
    int m_lastChannels = 0;
    AVSampleFormat m_lastFfmpegFormat = AV_SAMPLE_FMT_NONE;
    // 统计信息
    qint64 m_underruns = 0;
    qint64 m_overruns = 0;
    // 缓冲区管理
    static const int BUFFER_SIZE = 4096 * 4;  // 16KB
    std::vector<char> audioBuffer;

    int m_sampleRate;
    int m_channels;
    int m_bytesPerSample = 2;  // 16-bit PCM
    AVSampleFormat m_ffmpegFormat;

    int m_maxWriteBytes;
    bool m_isInited = false;

    // 初始化 Sonic 处理器
    bool initSonicProcessor();

};

#endif // AUDIOOUTPUT_H
