#ifndef VIDEODECODER_H
#define VIDEODECODER_H
#include "src/core/framequeue.h"
extern "C" {
#include <libavcodec/avcodec.h>    // 编解码核心库（最常用）
#include <libavformat/avformat.h>  // 格式处理核心库
#include <libavutil/avutil.h>      // 工具函数库
#include <libswscale/swscale.h>    // 图像缩放和色彩转换
#include <libavfilter/avfilter.h>  // 滤镜处理
#include <libavdevice/avdevice.h>  // 设备输入输出
#include <libavutil/imgutils.h>
}
#include <QObject>
#include"packetqueue.h"
#include"videoframe.h"
#include<QThread>
class VideoDecoder : public QObject
{
    Q_OBJECT
public:
    explicit VideoDecoder(QObject *parent = nullptr);
    ~VideoDecoder();

    bool init(AVCodecParameters* codecPar);
    void setPacketQueue(std::shared_ptr<PacketQueue<AVPacket>> queue);
    void setFrameQueue(std::shared_ptr<FrameQueue<VideoFrame>>queue);
    void setTimeBase(AVRational timeBase);
    void start();
    void pause();
    void stop();
    void processDecodedVideoFrame(AVFrame *frame);

    void flush();
    QAtomicInteger<bool> m_abort{false};
signals:
    void frameReady(const VideoFrame& frame);
    void startFinished();
    void finished();
    void stopped();
private:
    void allocateVideoFrameData(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame);

    void allocateYUV420PFrame(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame);
    void allocateNV12Frame(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame);
    void allocateRGB24Frame(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame,bool isBGR);
    void allocateRGBAFrame(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame);

    void convertToYUV420P(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame);
    double calculateFrameDuration(AVFrame* frame);
    void flushDecoder();

    AVCodecContext* m_codecContext = nullptr;
    std::shared_ptr<PacketQueue<AVPacket>> m_packetQueue;
    std::shared_ptr<FrameQueue<VideoFrame>> m_frameQueue;

    AVRational m_timeBase;

    double defaultDuration = 0.04;
    int framesDecoded = 0;
};

#endif // VIDEODECODER_H
