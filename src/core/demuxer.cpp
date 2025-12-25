#include "demuxer.h"
#include <qdebug.h>
#include<QAtomicInteger>
Demuxer::Demuxer(QObject *parent)
    : QObject{parent}
{

    m_abort = false;
}

Demuxer::~Demuxer()
{
    stop();
    QThread::msleep(500);
    emit finished();
    qDebug()<<"m_demuxer"<<"被delete";
}


bool Demuxer::openLocalFile(const QString &url)
{
    closeCurrentFile();
    if(!d_ptr){
        d_ptr = new DemuxerPrivate;
       // d_ptr->formatCtx = avformat_alloc_context();
    }
    int ret = avformat_open_input(&(d_ptr->formatCtx),url.toUtf8().constData(),nullptr,nullptr);
    if(ret<0){
        qDebug()<<"读取音视频失败";
        return false;
    }

    ret = avformat_find_stream_info(d_ptr->formatCtx,nullptr);
    if (ret < 0) {
        // 处理错误
        qDebug()<<"查找流失败";
        avformat_close_input(&(d_ptr->formatCtx));
        return false;
    }
    for (unsigned int i = 0; i < d_ptr->formatCtx->nb_streams; i++) {
        AVStream *stream = d_ptr->formatCtx->streams[i];
        if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && d_ptr->videoStreamIndex < 0) {
            d_ptr->videoStreamIndex = i;
            // 将视频流参数记录到 MediaInfo...
            AVCodecParameters *codecpar = stream->codecpar;
            m_mediaInfo->videoCodec = avcodec_get_name(codecpar->codec_id);
            m_mediaInfo->videoWidth = codecpar->width;
            m_mediaInfo->videoHeight = codecpar->height;
            m_mediaInfo->videoBitrate = codecpar->bit_rate;
            m_mediaInfo->frameRate = stream->avg_frame_rate;
            m_mediaInfo->videoDuration = stream->duration*av_q2d(stream->time_base);
            m_mediaInfo->videoTimeBase = stream->time_base;
            qDebug()<<"视频流里的timebase"<<av_q2d(m_mediaInfo->videoTimeBase);
            m_mediaInfo->setVideoStreamParameters(codecpar);
        } else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && d_ptr->audioStreamIndex < 0) {
            d_ptr->audioStreamIndex = i;
            // 将音频流参数记录到 MediaInfo...
            AVCodecParameters *codecpar = stream->codecpar;
            m_mediaInfo->audioCodec = avcodec_get_name(codecpar->codec_id);
            m_mediaInfo->sampleRate = codecpar->sample_rate;
            m_mediaInfo->channels =codecpar->ch_layout.nb_channels;
            //m_mediaInfo->channelLayout =av_channel_layout_describe(codecpar->ch_layout,);
            m_mediaInfo->sampleFormat = (AVSampleFormat)codecpar->format;
            m_mediaInfo->audioBitrate = codecpar->bit_rate;
            m_mediaInfo->audioDuration = stream->duration * av_q2d(stream->time_base);
            m_mediaInfo->audioTimeBase = stream->time_base;
            qDebug()<<"音频流里的timebase"<<av_q2d(m_mediaInfo->audioTimeBase);
            m_mediaInfo->setAudioStreamParameters(codecpar);

        }
    }
    if (d_ptr->videoStreamIndex == -1 && d_ptr->audioStreamIndex == -1) {
        avformat_close_input(&(d_ptr->formatCtx));
        return false;
    }
    return true;
}

bool Demuxer::openStream(const QString &url)
{
    closeCurrentFile();
    // 初始化指针
    if (!d_ptr) {
        d_ptr = new DemuxerPrivate;

    }

    // 清理旧的上下文（如果存在）
    if (d_ptr->formatCtx) {
        avformat_close_input(&d_ptr->formatCtx);
    }
    avformat_network_init();
    // 初始化选项字典
    AVDictionary* options = nullptr;

    if (url.startsWith("rtsp://")) {
        // RTSP直播优化参数
        av_dict_set(&options, "rtsp_transport", "tcp", 0);          // TCP传输更稳定
        av_dict_set(&options, "stimeout", "5000000", 0);            // 超时5秒
        av_dict_set(&options, "max_delay", "300000", 0);            // 300ms最大延迟
        av_dict_set(&options, "buffer_size", "4194304", 0);         // 4MB缓冲区
        av_dict_set(&options, "reorder_queue_size", "20", 0);       // 允许少量重排序
        av_dict_set(&options, "rtsp_flags", "prefer_tcp", 0);       // 优先使用TCP

        // 低延迟优化
        av_dict_set(&options, "fflags", "nobuffer", 0);             // 减少缓冲
        av_dict_set(&options, "flags", "low_delay", 0);             // 低延迟模式
        av_dict_set(&options, "analyzeduration", "1000000", 0);     // 1秒分析时长

    } else if (url.startsWith("http://") || url.startsWith("https://")) {
        // 判断是否为HLS（通常包含.m3u8或/playlist.m3u8等）
        if (url.contains(".m3u8")) {
            // HLS设置
            av_dict_set(&options, "http_persistent", "1", 0);
            av_dict_set(&options, "hls_prefer_native", "1", 0);
            av_dict_set(&options, "hls_flags", "single_file", 0);
            av_dict_set(&options, "rw_timeout", "5000000", 0);
        } else {
            // 默认按HTTP-FLV处理（因为FLV在直播中常见，且参数设置较为通用）
            av_dict_set(&options, "fflags", "nobuffer", 0);
            av_dict_set(&options, "flags", "low_delay", 0);
            av_dict_set(&options, "rw_timeout", "3000000", 0);
            av_dict_set(&options, "reconnect", "1", 0);
            av_dict_set(&options, "reconnect_on_network_error", "1", 0);
        }


    } else if (url.startsWith("rtmp://") || url.startsWith("rtmps://")) {
        // RTMP/RTMPS直播
        av_dict_set(&options, "rtmp_buffer", "1000", 0);            // 1秒缓冲区
        av_dict_set(&options, "rtmp_live", "live", 0);              // 直播模式
        av_dict_set(&options, "fflags", "nobuffer", 0);
        av_dict_set(&options, "rw_timeout", "5000000", 0);
        av_dict_set(&options, "stimeout", "5000000", 0);
    }

    // 通用优化参数（根据场景调整）
    // if (isLiveStream(url)) {  // 需要判断是否为直播流
    //     av_dict_set(&options, "probesize", "262144", 0);            // 256KB探测大小（直播可更小）
    //     av_dict_set(&options, "analyzeduration", "1000000", 0);     // 1秒分析时长
    //     av_dict_set(&options, "fflags", "+nobuffer+discardcorrupt", 0);
    //     av_dict_set(&options, "max_streams", "10", 0);              // 限制最大流数
    // } else {
    //     av_dict_set(&options, "probesize", "524288", 0);            // 点播用512KB
    //     av_dict_set(&options, "analyzeduration", "2000000", 0);     // 点播用2秒
   // }

    // 低延迟优化组合
    av_dict_set(&options, "avioflags", "direct", 0);                // 减少缓冲
    av_dict_set(&options, "flags", "+low_delay", 0);
    av_dict_set(&options, "strict", "experimental", 0);             // 允许实验性编解码器

    // 打开媒体流
    int ret = avformat_open_input(&d_ptr->formatCtx,
                                  url.toUtf8().constData(),
                                  nullptr, &options);

    // 检查未使用的选项
    if (options) {
        av_dict_free(&options);
        // 可以添加日志记录未使用的选项
    }

    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qDebug() << "无法打开网络流:" << url << "错误:" << errbuf;

        // 清理资源
        if (d_ptr->formatCtx) {
            avformat_close_input(&d_ptr->formatCtx);
        }
        return false;
    }

    // 进一步配置上下文
    d_ptr->formatCtx->flags |= AVFMT_FLAG_GENPTS;  // 生成时间戳

    // 获取流信息（使用更精确的方法）
    ret = avformat_find_stream_info(d_ptr->formatCtx, nullptr);
    if (ret < 0) {
        qDebug() << "无法获取流信息";
        avformat_close_input(&d_ptr->formatCtx);
        return false;
    }

    // 重置流索引
    d_ptr->videoStreamIndex = -1;
    d_ptr->audioStreamIndex = -1;

    // 遍历所有流，寻找视频和音频流
    for (unsigned int i = 0; i < d_ptr->formatCtx->nb_streams; i++) {
        AVStream *stream = d_ptr->formatCtx->streams[i];
        AVCodecParameters *codecpar = stream->codecpar;

        if (codecpar->codec_type == AVMEDIA_TYPE_VIDEO &&
            d_ptr->videoStreamIndex < 0) {

            d_ptr->videoStreamIndex = static_cast<int>(i);

            // 优化：检查视频流是否可用
            if (codecpar->width > 0 && codecpar->height > 0) {
                // 填充视频信息
                m_mediaInfo->videoCodec = avcodec_get_name(codecpar->codec_id);
                m_mediaInfo->videoWidth = codecpar->width;
                m_mediaInfo->videoHeight = codecpar->height;
                m_mediaInfo->videoBitrate = codecpar->bit_rate;
                m_mediaInfo->frameRate = stream->avg_frame_rate;

                // 计算时长（更安全的方法）
                if (stream->duration != AV_NOPTS_VALUE &&
                    stream->time_base.den > 0) {
                    m_mediaInfo->videoDuration = stream->duration *
                                                 av_q2d(stream->time_base);
                } else if (d_ptr->formatCtx->duration != AV_NOPTS_VALUE) {
                    // 使用容器时长作为备选
                    m_mediaInfo->videoDuration =
                        static_cast<double>(d_ptr->formatCtx->duration) / AV_TIME_BASE;
                }

                m_mediaInfo->videoTimeBase = stream->time_base;
                m_mediaInfo->setVideoStreamParameters(codecpar);

                qDebug() << "找到视频流: " << m_mediaInfo->videoCodec
                         << m_mediaInfo->videoWidth << "x" << m_mediaInfo->videoHeight;
            }

        } else if (codecpar->codec_type == AVMEDIA_TYPE_AUDIO &&
                   d_ptr->audioStreamIndex < 0) {

            d_ptr->audioStreamIndex = static_cast<int>(i);

            // 填充音频信息
            m_mediaInfo->audioCodec = avcodec_get_name(codecpar->codec_id);
            m_mediaInfo->sampleRate = codecpar->sample_rate;
            m_mediaInfo->channels = codecpar->ch_layout.nb_channels;

            // 处理声道布局
            char layout[64];
            if (av_channel_layout_describe(&codecpar->ch_layout,
                                           layout, sizeof(layout)) >= 0) {
                // 可以根据需要存储声道布局字符串
                // m_mediaInfo->channelLayout = layout;
            }

            m_mediaInfo->sampleFormat = static_cast<AVSampleFormat>(codecpar->format);
            m_mediaInfo->audioBitrate = codecpar->bit_rate;

            // 计算音频时长
            if (stream->duration != AV_NOPTS_VALUE &&
                stream->time_base.den > 0) {
                m_mediaInfo->audioDuration = stream->duration *
                                             av_q2d(stream->time_base);
            }

            m_mediaInfo->audioTimeBase = stream->time_base;
            m_mediaInfo->setAudioStreamParameters(codecpar);

            qDebug() << "找到音频流: " << m_mediaInfo->audioCodec
                     << m_mediaInfo->sampleRate << "Hz";
        }
    }

    // 检查是否至少找到一个流
    if (d_ptr->videoStreamIndex == -1 && d_ptr->audioStreamIndex == -1) {
        qDebug() << "未找到有效的音视频流";
        avformat_close_input(&d_ptr->formatCtx);
        return false;
    }

    // 输出统计信息
    av_dump_format(d_ptr->formatCtx, 0, url.toUtf8().constData(), 0);

    return true;
}
void Demuxer::pause()
{
    m_abort.storeRelease(true);
}

void Demuxer::start()
{
    m_abort.storeRelease(false);
    while (!m_abort.loadAcquire()) {
        AVPacket* packet = av_packet_alloc();
        if (!packet) {
            qDebug() << "无法分配AVPacket";
            break;
        }
        int ret = av_read_frame(d_ptr->formatCtx, packet);
        if (ret < 0) {
            // 读取完毕或出错
            av_packet_free(&packet);  // 释放分配的packet
            // 可以发送结束标记给队列
            AVPacket* endPacket = av_packet_alloc();
            endPacket->data = nullptr;
            endPacket->size = 0;
            m_videoPacketQueue->push(endPacket);
            m_audioPacketQueue->push(endPacket);
            qDebug() << "退出循环，ret =" << ret;
            break;
        }

        while(!m_abort.loadAcquire()){

            //判断包是音频还是视频
            if (packet->stream_index == d_ptr->videoStreamIndex) {
                // if(packet->dts!=packet->pts){
                //     packet->pts = packet->dts;
                // }
                if( m_videoPacketQueue->push(packet,1)){// 队列接管所有权
                    //qDebug()<<"video_packet_dts:"<<packet->dts<<" video_packet_pts:"<<packet->pts;
                    // count++;
                    // qDebug()<<count;
                    //qDebug()<<"m_videoPacketQueue->push(packet)";
                    break;
                }else{
                    //qDebug()<<"m_videoPacketQueue->push(packet)";
                    continue;
                }
            }
            if (packet->stream_index == d_ptr->audioStreamIndex) {
                if( m_audioPacketQueue->push(packet,1)){// 队列接管所有权
                    // count++;
                    // qDebug()<<count;
                   // qDebug()<<"m_audioPacketQueue->push(packet)";
                    break;
                }else{
                    continue;
                }
            }
            else {
                // 其他流（如字幕），直接释放
                av_packet_unref(packet);
                av_packet_free(&packet);
                break;
            }
        }

    }
    if(m_abort.loadAcquire()){
        emit stopped();
    }else{
        m_abort.storeRelease(false);
        emit startFinished();
    }
}

void Demuxer::close()
{

}


void Demuxer::stop()
{
    m_abort =true;

}

bool Demuxer::seek(qint64 pos)
{
    if (!d_ptr) {
        return false;
    }
    qDebug()<<"seek";
    // 1. 计算目标时间戳（以AV_TIME_BASE为单位）
    int64_t target_timestamp = static_cast<int64_t>(pos * AV_TIME_BASE);

    // 2. 限制在有效范围内
    int64_t duration =d_ptr->formatCtx->duration;
    if (duration > 0) {
        target_timestamp = std::max((int64_t)0, std::min(target_timestamp, duration));
    }

    // 3. 选择参考流（优先视频流，其次音频流）
    int stream_index = -1;
    int flags = 0;
    if (d_ptr->videoStreamIndex >= 0) {
        // 使用视频流作为参考
        stream_index = d_ptr->videoStreamIndex;
        // 使用AVSEEK_FLAG_BACKWARD跳转到关键帧
        flags = AVSEEK_FLAG_BACKWARD|AVSEEK_FLAG_FRAME;
    } else if (d_ptr->audioStreamIndex >= 0) {
        // 使用音频流作为参考
        stream_index = d_ptr->audioStreamIndex;
        flags = AVSEEK_FLAG_ANY;  // 音频通常可以精确跳转
    } else {
        // 没有有效的音视频流
        return false;
    }

    // 4. 将时间从AV_TIME_BASE转换到流的时间基准
    AVRational stream_time_base = d_ptr->formatCtx->streams[stream_index]->time_base;
    int64_t stream_timestamp = av_rescale_q(
        target_timestamp,
        AV_TIME_BASE_Q,  // {1, AV_TIME_BASE}
        stream_time_base
        );


    int ret = av_seek_frame(d_ptr->formatCtx, stream_index, stream_timestamp, flags);
    qDebug()<<"ret="<<ret;
    // 立即检查状态
    qDebug() << "=== POST-SEEK DIAGNOSTICS ===";

    // 1. 检查av_seek_frame返回值
    qDebug() << "av_seek_frame returned:" << ret;

    // 2. 尝试读取几个包看看
    AVPacket* test_pkt = av_packet_alloc();
    for (int i = 0; i < 3; i++) {
        int read_ret = av_read_frame(d_ptr->formatCtx, test_pkt);
        qDebug() << "Read packet" << i << ":" << read_ret
                 << "stream:" << (read_ret >= 0 ? test_pkt->stream_index : -1)
                 << "pts:" << (read_ret >= 0 ? test_pkt->pts : -1);

        if (read_ret >= 0) {
            av_packet_unref(test_pkt);
        } else {
            break;
        }
    }
    av_packet_free(&test_pkt);
    return true;

}

MediaInfo *Demuxer::getMediaInfo()
{
    return this->m_mediaInfo;
}

std::shared_ptr<PacketQueue<AVPacket>> Demuxer::getVideoPacketQueue()
{
    return this->m_videoPacketQueue;
}

std::shared_ptr<PacketQueue<AVPacket>> Demuxer::getAudioPacketQueue()
{
    return this->m_audioPacketQueue;
}

void Demuxer::setVideoPacketQueue(std::shared_ptr<PacketQueue<AVPacket>>queue)
{
    m_videoPacketQueue = queue;
}

void Demuxer::setAudioPacketQueue(std::shared_ptr<PacketQueue<AVPacket>>queue)
{
    m_audioPacketQueue = queue;
}

void Demuxer::setMediaInfo(MediaInfo *mediaInfo)
{
    if(m_mediaInfo == nullptr){
        m_mediaInfo = mediaInfo;
    }

}
void Demuxer::closeCurrentFile()
{
    if (!d_ptr) {
        return;
    }

    // 关闭格式上下文
    if (d_ptr->formatCtx) {
        avformat_close_input(&(d_ptr->formatCtx));
    }

    // 重置流索引
    d_ptr->videoStreamIndex = -1;
    d_ptr->audioStreamIndex = -1;

    // 重置媒体信息（可选）
    // if (m_mediaInfo) {
    //     m_mediaInfo->reset();
    // }
}
