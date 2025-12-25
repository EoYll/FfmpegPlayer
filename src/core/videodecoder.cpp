#include "videodecoder.h"
#include <qdebug.h>

VideoDecoder::VideoDecoder(QObject *parent)
    : QObject{parent}
{

}

VideoDecoder::~VideoDecoder()
{
    stop();
    QThread::msleep(500);
    emit finished();
}

bool VideoDecoder::init(AVCodecParameters *codecPar)
{

    // 查找解码器
    const AVCodec *codec = avcodec_find_decoder(codecPar->codec_id);
    if (!codec) {
        qDebug() << "Unsupported audio codec!";
        return false;
    }

    // 创建解码器上下文
    m_codecContext = avcodec_alloc_context3(codec);
    if (!m_codecContext) {
        qDebug() << "Failed to allocate audio codec context!";
        return false;
    }
    m_codecContext->thread_count = 0; // 或者通过参数配置
   // m_codecContext->flags |= AV_CODEC_FLAG_LOW_DELAY;
    //m_codecContext->has_b_frames = 150;  // 告知解码器有B帧

    //m_codecContext->thread_type = FF_THREAD_SLICE;
    //m_codecContext->thread_type = 0;
    m_codecContext->has_b_frames =1;

    // 复制参数
    if (avcodec_parameters_to_context(m_codecContext, codecPar) < 0) {
        qDebug() << "Failed to copy audio codec parameters!";
        return false;
    }

    if (avcodec_open2(m_codecContext, codec, nullptr) < 0) {
        qDebug() << "Failed to open audio codec!";
        return false;
    }
    //av_dict_free(&opts);
   // m_timeBase = m_codecContext->time_base;
    qDebug()<<"视频解码器里的timebase"<<av_q2d(m_timeBase);
    return true;
}

void VideoDecoder::setPacketQueue(std::shared_ptr<PacketQueue<AVPacket>> queue)
{
    m_packetQueue = queue;
}

void VideoDecoder::setFrameQueue(std::shared_ptr<FrameQueue<VideoFrame>> queue)
{
    m_frameQueue = queue;
}

void VideoDecoder::setTimeBase(AVRational timeBase)
{
    m_timeBase = timeBase;
}

void VideoDecoder::start()
{
    m_abort.storeRelease(false);
    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    bool flushRequested = false;
    while (!m_abort.loadAcquire()) {
        // 1. 从队列中取出一个包
        packet = m_packetQueue->pop(10);
        if (packet == nullptr) {
            // if (flushRequested) {
            //     // 队列已空，开始刷新解码器
            //     flushDecoder();
            //     break;
            // }
            continue;
        }
        // qDebug()<<"packet_dts"<<packet->dts;
        // qDebug()<<"packet_pts"<<packet->pts;

        int ret = avcodec_send_packet(m_codecContext, packet);
        av_packet_unref(packet);
        if (ret < 0 && ret != AVERROR(EAGAIN)) {
            qDebug() << "解码失败，错误码：" << ret ;
            break;
        }
        // 3. 接收解码后的帧
        while (ret >= 0&&!m_abort.loadAcquire()) {
            ret = avcodec_receive_frame(m_codecContext, frame);
            if (ret == AVERROR(EAGAIN)||ret == AVERROR_EOF) {
                //qDebug()<<"AVERROR(EAGAIN) || AVERROR_EOF";
                break;
            }
            else if (ret < 0) {
                qDebug()<<"接收失败";
                break;
            }
            // qDebug()<<"packet_dts: "<<frame->pkt_dts<<"\n "
            //          <<"frame_pts:"<<frame->pts<<"\n "
            //          <<"frame_pict_type: "<<frame->pict_type;
            // if (m_codecContext->max_b_frames == 0) {
            //     qDebug()<<"解码器不支持B帧！\n";

            // }
            //qDebug()<<"frame->dts"<<frame->pkt_dts;
            qDebug()<<"best_effort_timestamp:"<<frame->best_effort_timestamp;
            qDebug()<<"pts:"<<frame->pts;
            qDebug()<<"frame->pkt_dts"<<frame->pkt_dts;
            processDecodedVideoFrame(frame);
            //qDebug()<<"查看还未处理的视频帧"<<frame->pts;
            av_frame_unref(frame);

        }

    }
    av_frame_free(&frame);
    av_packet_free(&packet);
    if(flushRequested){
        auto frame = std::make_shared<VideoFrame>();
        frame ->isEnd = true;
        m_frameQueue->push(frame);
    }

    if(m_abort.loadAcquire()){
        emit stopped();
    }else{
        m_abort.storeRelease(false);
        emit startFinished();

    }
}

void VideoDecoder::pause()
{
    m_abort.storeRelease(true);
}


void VideoDecoder::stop()
{
    m_abort.storeRelease(true);
    //qDebug()<<"VideoDecoder::stop()";
}

void VideoDecoder::processDecodedVideoFrame(AVFrame *frame)
{
    // 创建VideoFrame对象
    auto videoFrame = std::make_shared<VideoFrame>();
    // 基础信息
    videoFrame->width = frame->width;
    videoFrame->height = frame->height;
    videoFrame->format = (AVPixelFormat)frame->format;
    videoFrame->pts_seconds =  frame->pts*av_q2d(m_timeBase);
    videoFrame->buffer_size = av_image_get_buffer_size(AVPixelFormat(frame->format),frame->width,frame->height,1);
    // 记录帧类型
    videoFrame->keyFrame = frame->key_frame;
    videoFrame->pictureType = frame->pict_type;
    // 复制行大小
    for (int i = 0; i < 4; i++) {
        videoFrame->linesize[i] = frame->linesize[i];
    }
    // 计算显示时间
    videoFrame->duration = calculateFrameDuration(frame);
    allocateVideoFrameData(videoFrame, frame);

    // 放入帧队列
    if (m_frameQueue) {
        m_frameQueue->push(videoFrame);
        // qDebug()<<"pts_second"<<videoFrame->pts_seconds;
        // qDebug()<<"pkd"<<frame->pkt_dts*av_q2d(m_timeBase);
        // qDebug()<<"帧类型:"<<frame->pict_type;
    }

    // 统计信息
    framesDecoded++;
    emit frameReady(*videoFrame);
}

void VideoDecoder::flush()
{
    if(m_codecContext){
        avcodec_flush_buffers(m_codecContext);
    }
}


void VideoDecoder::allocateVideoFrameData(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame)
{
    // 根据像素格式决定分配策略
    switch (videoFrame->format) {
    case AV_PIX_FMT_YUV420P:
    case AV_PIX_FMT_YUVJ420P:
        allocateYUV420PFrame(videoFrame, frame);
        break;
    case AV_PIX_FMT_NV12:
        allocateNV12Frame(videoFrame, frame);
        break;
    case AV_PIX_FMT_RGB24:
        allocateRGB24Frame(videoFrame, frame, false);  // RGB
        break;
    case AV_PIX_FMT_BGR24:
        allocateRGB24Frame(videoFrame, frame, true);   // BGR
        break;
    case AV_PIX_FMT_RGBA:
    case AV_PIX_FMT_BGRA:
    case AV_PIX_FMT_ARGB:
    case AV_PIX_FMT_ABGR:
        allocateRGBAFrame(videoFrame, frame);
        break;
    default:
        // 不支持的格式，转换为YUV420P
        //LOGW("Unsupported pixel format: %d, converting to YUV420P", videoFrame->format);
        convertToYUV420P(videoFrame, frame);
        break;
    }
}

void VideoDecoder::allocateYUV420PFrame(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame)
{
    videoFrame-> width = frame->width;
    videoFrame-> height = frame->height;

    videoFrame->dataY = frame->data[0];
    videoFrame->dataU = frame->data[1];
    videoFrame->dataV = frame->data[2];

    videoFrame->linesize[0] = frame->linesize[0];
    videoFrame->linesize[1] = frame->linesize[1];
    videoFrame->linesize[2] = frame->linesize[2];
    videoFrame->linesize[3] = 0;


}

void VideoDecoder::allocateNV12Frame(std::shared_ptr<VideoFrame> videoFrame, AVFrame *frame)
{
    int width = videoFrame->width;
    int height = videoFrame->height;

    // NV12: Y平面 + UV交织平面
    int ySize = width * height;
    int uvSize = ySize / 2;  // UV平面大小

    // 分配内存
    videoFrame->dataY = new uint8_t[ySize];
    uint8_t* uvData = new uint8_t[uvSize];

    // 设置跨距
    videoFrame->strideY = width;
    int uvStride = width;  // NV12的UV交织平面的跨距

    // 复制Y数据
    for (int i = 0; i < height; i++) {
        memcpy(videoFrame->dataY + i * videoFrame->strideY,
               frame->data[0] + i * frame->linesize[0],
               width);
    }

    // 复制UV数据
    for (int i = 0; i < height / 2; i++) {
        memcpy(uvData + i * uvStride,
               frame->data[1] + i * frame->linesize[1],
               width);
    }

    // 对于NV12，dataU和dataV指向同一块内存的不同部分
    // 这里简化处理，不分解U和V
    videoFrame->dataU = uvData;
    videoFrame->dataV = nullptr;  // NV12格式不单独提供V平面指针

    videoFrame->strideU = uvStride;
    videoFrame->strideV = 0;

    // 设置数据指针数组
    videoFrame->data[0] = videoFrame->dataY;
    videoFrame->data[1] = videoFrame->dataU;
    videoFrame->data[2] = nullptr;
    videoFrame->data[3] = nullptr;

    videoFrame->linesize[0] = videoFrame->strideY;
    videoFrame->linesize[1] = videoFrame->strideU;
    videoFrame->linesize[2] = 0;
    videoFrame->linesize[3] = 0;
}

void VideoDecoder::allocateRGB24Frame(std::shared_ptr<VideoFrame> videoFrame, AVFrame *frame, bool isBGR)
{
    int width = videoFrame->width;
    int height = videoFrame->height;

    // RGB24: 每个像素3字节
    int rgbSize = width * height * 3;

    // 分配内存
    uint8_t* rgbData = new uint8_t[rgbSize];

    // 设置跨距
    int stride = width * 3;

    // 复制数据
    for (int i = 0; i < height; i++) {
        memcpy(rgbData + i * stride,
               frame->data[0] + i * frame->linesize[0],
               stride);
    }

    // 对于RGB格式，我们只使用data[0]
    videoFrame->dataY = rgbData;
    videoFrame->dataU = nullptr;
    videoFrame->dataV = nullptr;

    videoFrame->strideY = stride;
    videoFrame->strideU = 0;
    videoFrame->strideV = 0;

    // 设置数据指针数组
    videoFrame->data[0] = videoFrame->dataY;
    videoFrame->data[1] = nullptr;
    videoFrame->data[2] = nullptr;
    videoFrame->data[3] = nullptr;

    videoFrame->linesize[0] = videoFrame->strideY;
    videoFrame->linesize[1] = 0;
    videoFrame->linesize[2] = 0;
    videoFrame->linesize[3] = 0;

    // 设置格式信息
    if (isBGR) {
        videoFrame->format = AV_PIX_FMT_BGR24;
    } else {
        videoFrame->format = AV_PIX_FMT_RGB24;
    }
}

void VideoDecoder::allocateRGBAFrame(std::shared_ptr<VideoFrame> videoFrame, AVFrame *frame)
{
    int width = videoFrame->width;
    int height = videoFrame->height;

    // RGBA: 每个像素4字节
    int rgbaSize = width * height * 4;

    // 分配内存
    uint8_t* rgbaData = new uint8_t[rgbaSize];

    // 设置跨距
    int stride = width * 4;

    // 复制数据
    for (int i = 0; i < height; i++) {
        memcpy(rgbaData + i * stride,
               frame->data[0] + i * frame->linesize[0],
               stride);
    }

    videoFrame->dataY = rgbaData;
    videoFrame->dataU = nullptr;
    videoFrame->dataV = nullptr;

    videoFrame->strideY = stride;
    videoFrame->strideU = 0;
    videoFrame->strideV = 0;

    // 设置数据指针数组
    videoFrame->data[0] = videoFrame->dataY;
    videoFrame->data[1] = nullptr;
    videoFrame->data[2] = nullptr;
    videoFrame->data[3] = nullptr;

    videoFrame->linesize[0] = videoFrame->strideY;
    videoFrame->linesize[1] = 0;
    videoFrame->linesize[2] = 0;
    videoFrame->linesize[3] = 0;
}

void VideoDecoder::convertToYUV420P(std::shared_ptr<VideoFrame>videoFrame, AVFrame *frame)
{
    // 创建SwsContext进行格式转换
    SwsContext* swsCtx = sws_getContext(
        frame->width, frame->height, static_cast<AVPixelFormat>(frame->format),
        frame->width, frame->height, AV_PIX_FMT_YUV420P,
        SWS_BILINEAR, nullptr, nullptr, nullptr);

    if (!swsCtx) {
        qWarning() << "VideoDecoder: failed to create sws context";
        return;
    }

    // 创建目标AVFrame
    AVFrame* dstFrame = av_frame_alloc();
    if (!dstFrame) {
        sws_freeContext(swsCtx);
        return;
    }

    dstFrame->width = frame->width;
    dstFrame->height = frame->height;
    dstFrame->format = AV_PIX_FMT_YUV420P;

    if (av_frame_get_buffer(dstFrame, 0) < 0) {
        av_frame_free(&dstFrame);
        sws_freeContext(swsCtx);
        return;
    }

    // 执行转换
    sws_scale(swsCtx, frame->data, frame->linesize, 0, frame->height,
              dstFrame->data, dstFrame->linesize);

    // 更新videoFrame的格式信息
    videoFrame->format = AV_PIX_FMT_YUV420P;

    // 分配YUV420P数据
    allocateYUV420PFrame(videoFrame, dstFrame);

    // 释放资源
    av_frame_free(&dstFrame);
    sws_freeContext(swsCtx);
}

double VideoDecoder::calculateFrameDuration(AVFrame *frame)
{


    // 方法2: 通过编解码器上下文
    if (m_codecContext) {
        // 检查是否有帧率信息
        if (m_codecContext->framerate.num && m_codecContext->framerate.den) {
            return 1.0 / av_q2d(m_codecContext->framerate);
        }
        // 如果 frame->repeat_pict 可用
        if (frame->repeat_pict > 0) {
            // 对于某些编码格式，如 MPEG2
            return 1.0 / av_q2d(m_codecContext->framerate) * (1 + frame->repeat_pict);
        }
    }

    // 方法3: 默认值
    return defaultDuration;  // 例如 0.04 对应 25fps
}

void VideoDecoder::flushDecoder()
{
    // 发送空包
    avcodec_send_packet(m_codecContext, nullptr);

    AVFrame *frame = av_frame_alloc();
    while (true) {
        int ret = avcodec_receive_frame(m_codecContext, frame);
        if (ret == AVERROR_EOF) {
            break;
        } else if (ret >= 0) {
            processDecodedVideoFrame(frame);
            av_frame_unref(frame);
        } else {
            break;
        }
    }
    av_frame_free(&frame);

    // 重置解码器
    avcodec_flush_buffers(m_codecContext);
}
