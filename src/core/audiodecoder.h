#ifndef AUDIODECODER_H
#define AUDIODECODER_H
extern "C" {
#include <libavcodec/avcodec.h>    // 编解码核心库（最常用）
#include <libavformat/avformat.h>  // 格式处理核心库
#include <libavutil/avutil.h>      // 工具函数库
#include <libswscale/swscale.h>    // 图像缩放和色彩转换
#include <libavfilter/avfilter.h>  // 滤镜处理
#include <libavdevice/avdevice.h>  // 设备输入输出


}
#include <QObject>
#include<QThread>
#include"packetqueue.h"
#include"audioframe.h"
#include"framequeue.h"

class AudioDecoder : public QObject
{
    Q_OBJECT
public:
    explicit AudioDecoder(QObject *parent = nullptr);
    ~AudioDecoder();

    bool init(AVCodecParameters* codecPar);
    void setPacketQueue(std::shared_ptr<PacketQueue<AVPacket>> queue);
    void setFrameQueue(std::shared_ptr<FrameQueue<AudioFrame>> queue);
    void setTimeBase(AVRational timeBase);
    void start();
    void stop();
    void pause();
    void flushDecoder();
    void processDecodedAudioFrame(AVFrame*frame);
    void flush();
    void processSpeedChange(AVFrame*frame);


    QAtomicInteger<bool> m_abort{false};
signals:
    void frameReady(const AudioFrame& frame);
    void startFinished();
    void stopped();
    void finished();
private:
    AVCodecContext* m_codecContext = nullptr;
    std::shared_ptr<PacketQueue<AVPacket>> m_packetQueue = nullptr;
    std::shared_ptr<FrameQueue<AudioFrame>> m_frameQueue = nullptr;
    AVRational m_timeBase;

    double m_speed =1.0;
};

#endif // AUDIODECODER_H
