#ifndef DEMUXER_H
#define DEMUXER_H
#include "packetqueue.h"
extern "C" {
#include <libavcodec/avcodec.h>    // 编解码核心库（最常用）
#include <libavformat/avformat.h>  // 格式处理核心库
#include <libavutil/avutil.h>      // 工具函数库
#include <libswscale/swscale.h>    // 图像缩放和色彩转换
#include <libavfilter/avfilter.h>  // 滤镜处理
#include <libavdevice/avdevice.h>  // 设备输入输出
}
#include <QObject>
#include"mediainfo.h"
#include<QThread>
class Demuxer : public QObject
{
    Q_OBJECT
public:
    class DemuxerPrivate {
    public:
        AVFormatContext *formatCtx = nullptr;
        int videoStreamIndex = -1;
        int audioStreamIndex = -1;
        // ... 其他成员变量
        ~DemuxerPrivate() {
            if (formatCtx) {
                avformat_close_input(&formatCtx);
            }
        }
    };
    explicit Demuxer(QObject *parent = nullptr);
    ~Demuxer();

    bool openLocalFile(const QString& url);
    bool openStream(const QString& url);
    void pause();
    void start();
    void close();
    void stop();
    bool seek(qint64 pos);
    MediaInfo* getMediaInfo();
    std::shared_ptr<PacketQueue<AVPacket>> getVideoPacketQueue();
    std::shared_ptr<PacketQueue<AVPacket>> getAudioPacketQueue();
    void setVideoPacketQueue(std::shared_ptr<PacketQueue<AVPacket>>queue);
    void setAudioPacketQueue(std::shared_ptr<PacketQueue<AVPacket>>queue);
    void setMediaInfo(MediaInfo* mediaInfo);
    void closeCurrentFile();
    QAtomicInteger<bool> m_abort{false};
signals:
    void videoPacketReady(AVPacket* packet);
    void audioPacketReady(AVPacket* packet);
    void mediaInfoReady(const MediaInfo& info);
    void startFinished();
    void stopped();
    void finished();
    void error(const QString& errorString);

private:

    //AVFormatContext* m_formatContext;
    MediaInfo* m_mediaInfo = nullptr;
    std::shared_ptr<PacketQueue<AVPacket>> m_videoPacketQueue;
    std::shared_ptr<PacketQueue<AVPacket>> m_audioPacketQueue;
    //int m_videoStreamIndex;
    //int m_audioStreamIndex;

    DemuxerPrivate * d_ptr = nullptr;
    mutable QMutex m_mutex;
};

#endif // DEMUXER_H
