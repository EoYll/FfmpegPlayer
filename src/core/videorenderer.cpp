#include "videorenderer.h"
#include <qcoreevent.h>
#include <qdatetime.h>
#include <qdebug.h>
#include<QThread>
#include<QtMultimedia/QAbstractVideoBuffer>
#include<QMediaDevices>
VideoRenderer::VideoRenderer(QObject *parent)
    : QObject(parent)
    , m_frameQueue(nullptr)
    , m_partialFrame(nullptr)
    , m_partialFrameOffset(0)
    , m_sync(nullptr)
    , m_videoSink(nullptr)
    , m_timerId(0)
    , m_isPlaying(false)
    , m_lastFrameTime(0)
    , m_frameCounter(0)
    , m_dropCounter(0)
    , m_elapsedTimer(new QElapsedTimer())
{
    // 初始化时可以选择创建默认的 videoSink，但通常由外部设置
    //m_videoSink = new QVideoSink(this);

}
VideoRenderer::~VideoRenderer()
{
    stop(); // 确保停止所有活动

}

void VideoRenderer::init(bool isNetworkStream)
{
    isNetworkStream = isNetworkStream;
    if(m_fillTimer){
        return;
    }
    m_fillTimer = new QTimer(this);
    connect(m_fillTimer, &QTimer::timeout,
            this, &VideoRenderer::fillFrame);

}

void VideoRenderer::setFrameQueue(std::shared_ptr<FrameQueue<VideoFrame>> queue)
{
    m_frameQueue = queue;
}

void VideoRenderer::setSynchronizer(Synchronizer *sync)
{
    m_sync = sync;
}

void VideoRenderer::preload()
{
    // if (!m_frameQueue || !m_videoSink) {
    //     return;
    // }
    // std::shared_ptr<VideoFrame> frame = m_frameQueue->pop();
    // auto qvf = convertToQVideoFrame(frame);
    // if (qvf.isValid()) {
    //     emit frameReady(qvf,frame->pts_seconds);
    // }

}

void VideoRenderer::setTargetFrameRate(double frameRate)
{
    m_targetFrameRate = frameRate;
}

void VideoRenderer::play()
{
    //preload();
    m_abort.storeRelease(false);
    // m_fillTimer->start(4);
    // m_elapsedTimer->start();
    while(!m_abort.loadAcquire()){
        fillFrame();
    }
}


void VideoRenderer::stop()
{
    // if (m_timerId != 0) {
    //     killTimer(m_timerId);
    //     m_timerId = 0;
    // }
    m_fillTimer->stop();
    m_isPlaying = false;
    m_partialFrame = nullptr;
    m_partialFrameOffset = 0;

    qDebug() << "VideoRenderer stopped. Rendered" << m_frameCounter << "frames, dropped" << m_dropCounter << "frames";
}

void VideoRenderer::pause()
{
    m_abort.storeRelease(true);
    m_fillTimer->stop();
    // if (m_isPlaying) {
    //     m_fillTimer->stop();
    //     m_isPlaying = false;
    // } else {
    //     play();
    // }
}

void VideoRenderer::setSpeed(double speed)
{
    m_speed = speed;
}

Q_INVOKABLE void VideoRenderer::setVideoSink(QVideoSink *videoSink)
{
    m_videoSink = videoSink;

}
std::shared_ptr<VideoFrame> VideoRenderer::readFrameFromQueue(bool block, int timeoutMs)
{
    if (!m_frameQueue) {
        return nullptr;
    }

    std::shared_ptr<VideoFrame> frame = nullptr;

    if (block) {
        // 阻塞读取
        frame = m_frameQueue-> pop(timeoutMs);
    } else {
        // 非阻塞读取
        frame = m_frameQueue->pop();
    }
    // 如果获取到帧，检查帧是否过期
    if (frame && m_sync) {
        qint64 currentPts = m_sync->getMasterClock(); // 获取当前播放位置的时间戳

        // 如果帧的时间戳远小于当前播放位置（比如超过100ms），说明帧已过期
        if (frame->pts_seconds < currentPts - 0.1) {
            m_dropCounter++;
            qDebug() << "Dropping expired frame. Frame PTS:" << frame->pts_seconds
                     << ", Current PTS:" << currentPts
                     << ", Diff:" << (currentPts - frame->pts_seconds);

            // 丢弃过期帧，递归读取下一帧
            return readFrameFromQueue(block, timeoutMs);
        }
    }

    return frame;
}



void VideoRenderer::fillFrame() {

    if (m_abort.loadAcquire()||!m_frameQueue || !m_videoSink) {
        return;
    }
    // 从视频帧队列获取一帧
    //qDebug()<<"1 "<<m_elapsedTimer->elapsed();
    auto frame = m_frameQueue->pop();
    //qDebug()<<"2 "<<m_elapsedTimer->elapsed();
    if (!frame) {
        return;
    }
    // 计算时间差
    double audio_time = m_sync->getAudioClock();
    double pts = frame->pts_seconds;
    double diff = pts - audio_time;
    //qDebug()<<"3 "<<m_elapsedTimer->elapsed();
    // // 如果视频落后太多，跳过此帧
    if (diff < -0.03||diff>1) {  // 落后30ms以上
        removeframe+=1;
        qDebug()<<"舍弃了"<<removeframe<<"帧";
        return;
    }

    // 如果视频超前，等待同步
    if (diff > 0.05&&diff<=1) {  // 超前1ms以上
        QThread::msleep(static_cast<unsigned long>( diff*1000));
    }

    //qDebug()<<"4 "<<m_elapsedTimer->elapsed();
    // 转换为QVideoFrame
    auto qvf = convertToQVideoFrame(frame);
    //qDebug()<<"5 "<<m_elapsedTimer->elapsed();
    emit frameReady(qvf,frame->pts_seconds);
    //qDebug()<<"frameReady";
    //qDebug()<<"6 "<<m_elapsedTimer->elapsed();

}
// 计算同步容忍度的辅助函数
double VideoRenderer::calculateSyncTolerance() {
    // 基础容忍度，可以根据需要调整
    double baseTolerance = 0.04; // 40毫秒

    // 根据播放速度调整容忍度
    if (m_speed > 2.0) {
        // 高倍速播放，容忍度降低，因为帧率很高
        baseTolerance /= m_speed;
    } else if (m_speed < 0.5) {
        // 慢速播放，容忍度增加
        baseTolerance *= (1.0 / m_speed);
    }

    // // 如果性能监控显示同步不稳定，增加容忍度
    // if (m_perfMonitor && m_perfMonitor->getSyncStability() > 0.1) {
    //     baseTolerance *= 1.5;
    // }

    return qBound(0.01, baseTolerance, 0.1); // 限制在10ms到100ms之间
}

// 自适应等待函数
void VideoRenderer::adaptiveWait(double waitTimeSeconds) {
    if (waitTimeSeconds <= 0) return;

    // 将秒转换为微秒
    unsigned long waitTimeUs = static_cast<unsigned long>(waitTimeSeconds * 1000000);

    if (waitTimeUs > 10000) { // 10毫秒以上
        // 长时间等待，分片进行以便响应停止请求
        unsigned long chunkUs = 5000; // 5毫秒一个块
        unsigned long chunks = waitTimeUs / chunkUs;
        unsigned long remainder = waitTimeUs % chunkUs;

        for (unsigned long i = 0; i < chunks; ++i) {
            if (m_abort.loadAcquire()) return;
            QThread::usleep(chunkUs);
        }

        if (remainder > 0) {
            if (m_abort.loadAcquire()) return;
            QThread::usleep(remainder);
        }
    } else {
        // 短时间等待，直接进行
        QThread::usleep(waitTimeUs);
    }
}

// 渲染帧函数
void VideoRenderer::renderFrame(std::shared_ptr<VideoFrame> frame) {
    if (!frame || !m_videoSink) return;

    // 转换为QVideoFrame
    auto qvf = convertToQVideoFrame(frame);
    // 发送帧到显示
    emit frameReady(qvf,frame->pts_seconds);
    // 更新视频时钟
    //m_sync->setAu(frame->pts_seconds);

    // 从队列中弹出已渲染的帧
    m_frameQueue->pop();
}
// 自适应策略调整
void VideoRenderer::adaptStrategy()
{
    static int totalProcessed = 0;
    static int totalRendered = 0;
    static auto lastAdaptTime = std::chrono::steady_clock::now();

    totalProcessed++;
    if (m_frameCounter > totalRendered) {
        totalRendered = m_frameCounter;
    }

    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - lastAdaptTime).count();

    if (elapsed >= 5) { // 每5秒调整一次
        double renderRatio = totalRendered / (double)totalProcessed;

        // 根据渲染比例调整策略
        if (renderRatio < 0.3 && m_speed <= 1.0) {
            // 渲染比例太低，放宽跳帧条件
            // 可以记录日志或调整内部参数
            qDebug() << "Low render ratio:" << renderRatio << " speed:" << m_speed;
        }

        // 重置计数器
        totalProcessed = 0;
        totalRendered = 0;
        lastAdaptTime = now;
    }
}
void VideoRenderer::updateSkipStrategy()
{
    if (m_speed <= 1.0) {
        m_skipThreshold = 0;
        return;
    }

    // 方法1：基于速度的固定比例跳帧
    m_skipThreshold = static_cast<int>(m_speed) - 1;

    // // 方法2：基于帧率的跳帧（如果有帧率信息）
    // if (m_frameRate > 0) {
    //     double targetInterval = 1.0 / (m_frameRate * m_speed);
    //     double actualInterval = 1.0 / m_frameRate;
    //     m_skipThreshold = static_cast<int>(actualInterval / targetInterval) - 1;
    // }

    // 限制最大跳帧数，避免卡顿
    m_skipThreshold = std::min(m_skipThreshold, 8);

    // 根据速度调整非关键帧的最大跳过数量
    if (m_speed > 2.0) {
        MAX_NON_KEYFRAME_SKIP = static_cast<int>(15 / m_speed);  // 高速时跳过更多非关键帧
    } else {
        MAX_NON_KEYFRAME_SKIP = 10;
    }
}

QVideoFrame VideoRenderer::convertToQVideoFrame(std::shared_ptr<VideoFrame> avFrame)
{

    QSize size(avFrame->width,avFrame->height);
    QVideoFrameFormat format(size,ffmpegToQtPixelFormat(avFrame->format));
    QVideoFrame videoFrame(format);
    if (videoFrame.map(QVideoFrame::WriteOnly)) {
        uchar* dstY = videoFrame.bits(0);
        uchar* dstU = videoFrame.bits(1);
        uchar* dstV = videoFrame.bits(2);

        // if (!dstY || !dstU || !dstV) {
        //     videoFrame.unmap();
        //     return;
        // }

        // 获取行对齐信息
        int dstStrideY = videoFrame.bytesPerLine(0);
        int dstStrideU = videoFrame.bytesPerLine(1);
        int dstStrideV = videoFrame.bytesPerLine(2);

        int srcStrideY = avFrame->linesize[0];
        int srcStrideU = avFrame->linesize[1];
        int srcStrideV = avFrame->linesize[2];

        int height = videoFrame.height();

        // 逐行复制，处理不同的行对齐
        for (int i = 0; i < height; ++i) {
            memcpy(dstY + i * dstStrideY,
                   avFrame->dataY + i * srcStrideY,
                   avFrame->width);
        }
        // UV平面高度通常是Y的一半（对于YUV420）
        for (int i = 0; i < height / 2; ++i) {
            memcpy(dstU + i * dstStrideU,
                   avFrame->dataU + i * srcStrideU,
                avFrame->width/2);
            memcpy(dstV + i * dstStrideV,
                   avFrame->dataV + i * srcStrideV,
                   avFrame->width/2);
        }
        videoFrame.unmap();
    }
    return videoFrame;
}
QVideoFrameFormat::PixelFormat VideoRenderer::ffmpegToQtPixelFormat(AVPixelFormat avFormat)
{
    switch (avFormat) {
    // case AV_PIX_FMT_RGB24:
    //     return QVideoFrameFormat::Format_RG;
    // case AV_PIX_FMT_BGR24:
    //     return QVideoFrameFormat::Format_RGB888;
    case AV_PIX_FMT_ARGB:
        return QVideoFrameFormat::Format_ARGB8888;
    case AV_PIX_FMT_RGBA:
        return QVideoFrameFormat::Format_RGBA8888;
    case AV_PIX_FMT_BGRA:
        return QVideoFrameFormat::Format_BGRA8888;
    case AV_PIX_FMT_YUV420P:
    case AV_PIX_FMT_YUVJ420P:
        return QVideoFrameFormat::Format_YUV420P;
    case AV_PIX_FMT_NV12:
        return QVideoFrameFormat::Format_NV12;
    case AV_PIX_FMT_NV21:
        return QVideoFrameFormat::Format_NV21;
    case AV_PIX_FMT_YUYV422:
        return QVideoFrameFormat::Format_YUYV;
    case AV_PIX_FMT_UYVY422:
        return QVideoFrameFormat::Format_UYVY;
    default:
        return QVideoFrameFormat::Format_Invalid;
    }
}

QVideoFrame VideoRenderer::convertToStandardFormat(std::shared_ptr<VideoFrame> vf)
{
    if (!vf) {
        return QVideoFrame();
    }

    int width = vf->width;
    int height = vf->height;

    // 创建标准格式
    QVideoFrameFormat format(QSize(width, height), QVideoFrameFormat::Format_ARGB8888);
    QVideoFrame qvf(format);

    if (!qvf.map(QVideoFrame::WriteOnly)) {
        qWarning() << "Failed to map QVideoFrame for conversion";
        return QVideoFrame();
    }
    // 获取SwsContext进行格式转换
    SwsContext* swsContext = sws_getContext(
        width, height, vf->format,
        width, height, AV_PIX_FMT_BGRA,
        SWS_BILINEAR, nullptr, nullptr, nullptr
        );

    if (!swsContext) {
        qWarning() << "Failed to create SwsContext for format conversion";
        qvf.unmap();
        return QVideoFrame();
    }

    // 准备源数据
    const uint8_t* srcData[4] = { nullptr };
    int srcLinesize[4] = { 0 };

    for (int i = 0; i < 4; ++i) {
        srcData[i] = vf->data[i];
        srcLinesize[i] = vf->linesize[i];
    }

    // 准备目标数据
    uint8_t* dstData[4] = { qvf.bits(0), nullptr, nullptr, nullptr };
    int dstLinesize[4] = { qvf.bytesPerLine(0), 0, 0, 0 };

    // 执行转换
    sws_scale(swsContext, srcData, srcLinesize, 0, height, dstData, dstLinesize);

    // 清理
    sws_freeContext(swsContext);
    qvf.unmap();

    return qvf;
}
void VideoRenderer::adjustTimerInterval(qint64 actualInterval)
{
    return;
    if (!m_sync || m_timerId == 0) {
        return;
    }

    // 从同步器获取目标帧率
    double targetFps = m_sync->getTargetFps();
    if (targetFps <= 0) {
        targetFps = 60.0; // 默认60fps
    }

    // 计算目标间隔（毫秒）
    int targetInterval = static_cast<int>(1000.0 / targetFps);


    // 如果间隔变化超过10%，重新设置定时器
    if (abs(targetInterval - actualInterval) > actualInterval * 0.1) {
        //killTimer(m_timerId);
        m_timerId = startTimer(targetInterval, Qt::PreciseTimer);
        qDebug() << "Timer interval adjusted from" << actualInterval
                 << "to" << targetInterval << "ms (FPS:" << targetFps << ")";
    }
}
