#include "audiodecoder.h"
#include <qdebug.h>

AudioDecoder::AudioDecoder(QObject *parent)
    : QObject{parent}
{
}

AudioDecoder::~AudioDecoder()
{
    stop();
    QThread::msleep(500);
    emit finished();
}

bool AudioDecoder::init(AVCodecParameters *codecPar)
{
    // 查找解码器
    const AVCodec *codec = avcodec_find_decoder(codecPar->codec_id);
    qDebug()<<"codecPar->codec_id"<<codecPar->codec_id;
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
    m_codecContext->thread_count = 4; // 或者通过参数配置
    m_codecContext->thread_type = FF_THREAD_FRAME;
    // 复制参数
    if (avcodec_parameters_to_context(m_codecContext, codecPar) < 0) {
        qDebug() << "Failed to copy audio codec parameters!";
        return false;
    }
    // 打开解码器
    if (avcodec_open2(m_codecContext, codec, nullptr) < 0) {
        qDebug() << "Failed to open audio codec!";
        return false;
    }
    qDebug()<<"m_codecContext初始化完成";
    return true;

}

void AudioDecoder::setPacketQueue(std::shared_ptr<PacketQueue<AVPacket>> queue)
{
    m_packetQueue = queue;
}

void AudioDecoder::setFrameQueue(std::shared_ptr<FrameQueue<AudioFrame>> queue)
{
    m_frameQueue = queue;
}

void AudioDecoder::setTimeBase(AVRational timeBase)
{
    m_timeBase = timeBase;
}

void AudioDecoder::start()
{
    m_abort.storeRelease(false);
    AVFrame *frame = av_frame_alloc();
    bool flushRequested = false;
    if (!frame) {
        qDebug() << "无法分配AVFrame";
        return;
    }
    while (!m_abort.loadAcquire()) {
        AVPacket *pkt = m_packetQueue->pop(5);
        if (pkt == nullptr) {
            if (flushRequested) {
                // 队列已空，开始刷新解码器
                flushDecoder();
                break;
            }
            continue;
        }
        // 检查是否是刷新标记
        if (pkt->data == nullptr && pkt->size == 0) {
            flushRequested = true;
            //av_packet_free(&pkt);
            continue;
        }
        // 发送数据包到解码器
        int ret = avcodec_send_packet(m_codecContext, pkt);
        //qDebug() << "avcodec_send_packet 返回:" << ret;
        // 释放从队列获取的packet
        av_packet_unref(pkt);
        av_packet_free(&pkt);  // 注意：队列应该返回独立的AVPacket*

        if (ret < 0 && ret != AVERROR(EAGAIN)) {
            // 错误处理
            qDebug() << "avcodec_send_packet 错误:" << ret;
            break;
        }

        // 接收解码后的帧
        while (!m_abort.loadAcquire()) {
            ret = avcodec_receive_frame(m_codecContext, frame);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                //qDebug() << "AVERROR(EAGAIN) || AVERROR_EOF" << ret;
                break;
            } else if (ret < 0) {
                qDebug() << "avcodec_receive_frame 错误:" << ret;
                break;
            }

            if (frame->nb_samples > 0) {
                //qDebug()<<"接收完成";
                processSpeedChange(frame);
                processDecodedAudioFrame(frame);
            }
            // 注意：这里只需要unref，不要free
            av_frame_unref(frame);
        }
    }
    // 循环结束后释放资源
    if (frame) {
        av_frame_free(&frame);
    }
    if(flushRequested){
        auto frame = std::make_shared<AudioFrame>();
        frame ->isEnd = true;
        m_frameQueue->push(frame);
    }
    if(m_abort.loadAcquire()){
        emit stopped();

    }else{
        m_abort.storeRelease(false);
        emit startFinished();
    }
    // 刷新解码器缓冲区
    //flushDecoder();
    //qDebug()<<"暂停:audioDecoder";
    //emit finished();
}


void AudioDecoder::stop()
{
    m_abort.storeRelease(true);
    qDebug()<<"AudioDecoder::stop()";
}

void AudioDecoder::pause()
{
    m_abort.storeRelease(true);
    qDebug()<<"暂停:audioDecoder";
}

void AudioDecoder::flushDecoder()
{
    // 发送空包
    avcodec_send_packet(m_codecContext, nullptr);

    AVFrame *frame = av_frame_alloc();
    while (true) {
        int ret = avcodec_receive_frame(m_codecContext, frame);
        if (ret == AVERROR_EOF) {
            break;
        } else if (ret >= 0) {
            processDecodedAudioFrame(frame);
            av_frame_unref(frame);
        } else {
            break;
        }
    }
    av_frame_free(&frame);

    // 重置解码器
    avcodec_flush_buffers(m_codecContext);
}

void AudioDecoder::processDecodedAudioFrame(AVFrame *frame)
{
    // 创建AudioFrame对象
    auto audioFrame = std::make_shared<AudioFrame>();

    // 填充音频帧信息
    audioFrame->channels = frame->ch_layout.nb_channels;
    audioFrame->sampleRate = frame->sample_rate;
    audioFrame->nbSamples = frame->nb_samples;
    audioFrame->pts_seconds = frame->pts*av_q2d(m_timeBase);  // 转换为秒
    audioFrame->isPlanar = av_sample_fmt_is_planar(AVSampleFormat(frame->format));
    // 记录样本格式
    audioFrame->sampleFormat = (AVSampleFormat)frame->format;
    // 计算时长（秒）
    audioFrame->duration = (double)frame->nb_samples / frame->sample_rate;
    // 获取音频数据大小
    int dataSize = av_samples_get_buffer_size(
        nullptr, frame->ch_layout.nb_channels,
        frame->nb_samples,
        (AVSampleFormat)frame->format, 0
        );



    int bytesPerSample = av_get_bytes_per_sample(AVSampleFormat(frame->format));
    if(audioFrame->isPlanar){
        // 计算每个声道的大小
        int samplesPerChannel = frame->nb_samples;
        int channelSize = samplesPerChannel * bytesPerSample;

        // 分配内存（交错格式存储）
        audioFrame->dataSize = channelSize * frame->ch_layout.nb_channels;
        audioFrame->data = new uint8_t[audioFrame->dataSize];
        // 将平面数据转换为交错格式
        uint8_t* dst = audioFrame->data;
        for (int sample = 0; sample < frame->nb_samples; sample++) {
            for (int ch = 0; ch < frame->ch_layout.nb_channels; ch++) {
                uint8_t* src = (ch < 8 && frame->data[ch])
                ? frame->data[ch] + (sample * bytesPerSample)
                : nullptr;
                src ? memcpy(dst, src, bytesPerSample) : memset(dst, 0, bytesPerSample);
                dst += bytesPerSample;
            }
        }
    }else{
        // 分配并复制音频数据
        audioFrame->data = new uint8_t[dataSize];
        memcpy(audioFrame->data, frame->data[0], dataSize);
        audioFrame->dataSize = dataSize;
    }

    //放入帧队列
    if (m_frameQueue) {
        m_frameQueue->push(audioFrame);
    }

}

void AudioDecoder::flush()
{
    if (m_codecContext) {
        avcodec_flush_buffers(m_codecContext);

    }
}

void AudioDecoder::processSpeedChange(AVFrame *frame)
{
    // // 使用libsonic或soundtouch进行音频变速
    // sonicSetSpeed(m_sonicStream, static_cast<float>(m_speed));

    // // 处理音频数据
    // int samples_written = sonicWriteFloatToStream(m_sonicStream,
    //                                               reinterpret_cast<float*>(frame->data[0]),
    //                                               frame->nb_samples);

    // int samples_read = sonicReadFloatFromStream(m_sonicStream,
    //                                             m_processedBuffer,
    //                                             frame->nb_samples * static_cast<int>(m_speed));
}
