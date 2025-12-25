#ifndef VIDEORENDERER_H
#define VIDEORENDERER_H

#include <QObject>
#include "src/core/framequeue.h"
#include "src/core/synchronizer.h"
#include"videoframe.h"
#include"QImage"
#include <qaudioformat.h>
#include<qtimer.h>
#include<QtMultimedia/QVideoSink>
#include<QtMultimedia/QVideoFrame>
#include<QtMultimedia/QVideoFrameFormat>
#include<QElapsedTimer>
extern "C" {
#include <libavcodec/avcodec.h>    // 编解码核心库（最常用）
#include <libavformat/avformat.h>  // 格式处理核心库
#include <libavutil/avutil.h>      // 工具函数库
#include <libswscale/swscale.h>    // 图像缩放和色彩转换
#include <libavfilter/avfilter.h>  // 滤镜处理
#include <libavdevice/avdevice.h>  // 设备输入输出
#include <libavutil/imgutils.h>
}


class VideoRenderer : public QObject
{
    Q_OBJECT
    //Q_PROPERTY(QVideoSink* videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
public:
    VideoRenderer(QObject *parent = nullptr);
    ~VideoRenderer();
    void init(bool isNetworkStream);
    // 设置帧队列
    void setFrameQueue(std::shared_ptr<FrameQueue<VideoFrame>> queue);

    // 设置同步器
    void setSynchronizer(Synchronizer* sync);
    //预加载
    void preload();

    void setTargetFrameRate(double frameRate);
    // 控制方法
    void play();
    void stop();
    void pause();

    void setSpeed(double speed);
    Q_INVOKABLE void setVideoSink(QVideoSink* videoSink);




    QAtomicInteger<bool> m_abort{false};
signals:
    //void videoSinkChanged();
    void finished ();
    void frameReady(QVideoFrame vf,double);
    void stopped();
private:
    void fillFrame();
    void updateSkipStrategy();
    std::shared_ptr<VideoFrame>readFrameFromQueue(bool block, int timeoutMs);

    QVideoFrame convertToQVideoFrame(std::shared_ptr<VideoFrame> vf);
    QVideoFrameFormat::PixelFormat ffmpegToQtPixelFormat(AVPixelFormat avFormat);
    QVideoFrame convertToStandardFormat(std::shared_ptr<VideoFrame> vf);
    void adjustTimerInterval(qint64 actualInterval);
    void adaptStrategy();


    void onFrameDecoded();
    void adaptiveWait(double waitTimeSeconds);
    void renderFrame(std::shared_ptr<VideoFrame> frame);
    double calculateSyncTolerance();

private:

    std::shared_ptr<FrameQueue<VideoFrame>> m_frameQueue = nullptr;
    std::shared_ptr<VideoFrame> m_partialFrame;
    std::shared_ptr<VideoFrame>m_currrentFrame=nullptr;
    int m_partialFrameOffset;
    Synchronizer* m_sync = nullptr;
    QVideoSink* m_videoSink;
    QVideoFrameFormat m_format;
    int m_timerId;
    bool m_isPlaying;
    int m_lastFrameTime;
    int m_frameCounter;
    int m_dropCounter;
    QTimer* m_fillTimer=nullptr;
    QElapsedTimer* m_elapsedTimer;
    double m_speed =1.0;
    int m_targetFrameRate =120;

    QTimer* avgTimer = nullptr;
    int m_skipCounter = 0;
    int m_skipThreshold = 0;
    int m_nonKeyFrameSkipCount = 0;  // 连续跳过的非关键帧计数
    int MAX_NON_KEYFRAME_SKIP = 10;  // 最大连续跳过非关键帧数
    std::shared_ptr<VideoFrame> m_lastKeyFrame = nullptr;  // 最近的关键帧缓存


    // 在类中添加
    QMutex m_renderMutex;
    QWaitCondition m_renderCondition;

    double m_lastRenderedPts =0.0;

    //double m_lastRenderedPts = -1;
    qint64 m_lastRenderTime = 0;
    double m_videoFrameRate = 120.0; // 默认30fps，需要根据视频实际设置

    bool m_isNetworkStream = false;

    int removeframe = 0;
};

#endif // VIDEORENDERER_H
