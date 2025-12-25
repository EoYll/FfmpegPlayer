#include "audiooutput.h"
#include<QDebug>
#include<QThread>
#include<QTime>
// audiooutput.cpp
AudioOutput::AudioOutput( QObject *parent)
    : QObject{parent} {
    //m_clockTimer.start();
    //获取默认音频设备
    m_device = QMediaDevices::defaultAudioOutput();
    // 设置高优先级，确保音频播放流畅
    //setPriority(QThread::TimeCriticalPriority);

    if (m_device.isNull()) {
        qWarning() << "No audio output device available";
        return ;
    }
}

AudioOutput::~AudioOutput() {
    stop();    
   // wait();

}
bool AudioOutput::init(int sampleRate, int channels,
                       AVSampleFormat ffmpegFormat) {
    // 如果已经初始化且参数相同，直接返回成功
    if (m_isInited) {
        if (m_sampleRate == sampleRate &&
            m_channels == channels &&
            m_lastFfmpegFormat == ffmpegFormat) {
            return true;
        }
        // 参数不同，需要重新初始化
        cleanup();
    }

    // 保存参数用于后续比较
    m_lastSampleRate = sampleRate;
    m_lastChannels = channels;
    m_lastFfmpegFormat = ffmpegFormat;

    // 1. 配置音频格式
    QAudioFormat::SampleFormat qtFormat = convertToQtFormat(ffmpegFormat);
    m_format.setSampleRate(sampleRate);
    m_format.setChannelCount(channels);
    m_format.setSampleFormat(qtFormat);

    // 2. 检查格式是否支持
    QAudioDevice outputDevice = QMediaDevices::defaultAudioOutput();
    if (!outputDevice.isFormatSupported(m_format)) {
        qWarning() << "音频格式不支持，尝试查找相近格式";

        // 尝试使用默认格式
        m_format = outputDevice.preferredFormat();

        // 保持采样率和声道数
        m_format.setSampleRate(sampleRate);
        m_format.setChannelCount(channels);

        if (!outputDevice.isFormatSupported(m_format)) {
            qWarning() << "找不到支持的音频格式";
            return false;
        }

        qInfo() << "使用替代音频格式:"
                << "采样率:" << m_format.sampleRate()
                << "声道数:" << m_format.channelCount()
                << "采样格式:" << m_format.sampleFormat();
    }

    // 3. 更新成员变量
    m_sampleRate = m_format.sampleRate();
    m_channels = m_format.channelCount();
    m_bytesPerSample = m_format.bytesPerSample();

    // 4. 初始化Sonic处理器（用于变速变调）
    if (!initSonicProcessor()) {
        qWarning() << "初始化Sonic处理器失败";
        cleanup();
        return false;
    }

    // 5. 创建音频输出设备
    m_audioSink = new QAudioSink(outputDevice, m_format, this);
    if (!m_audioSink) {
        qWarning() << "创建QAudioSink失败";
        cleanup();
        return false;
    }

    // 6. 设置缓冲区大小
    int frameSize = m_format.bytesPerFrame();
    int bufferSize = frameSize * (m_sampleRate / 100) * 40; // 400ms缓冲区
    m_audioSink->setBufferSize(bufferSize);
    qDebug() << "音频输出缓冲区大小:" << bufferSize << "字节";

    // 7. 启动音频输出
    m_audioIO = m_audioSink->start();
    if (!m_audioIO) {
        qWarning() << "启动音频输出失败";
        cleanup();
        return false;
    }

    // 8. 连接信号槽
    setupConnections();

    // 9. 创建和启动填充定时器
    m_fillTimer = new QTimer(this);
    m_fillTimer->setInterval(10); // 10ms间隔
    m_fillTimer->setTimerType(Qt::PreciseTimer);
    connect(m_fillTimer, &QTimer::timeout,
            this, &AudioOutput::fillAudioBuffer);

    // 10. 设置初始音量
    if (m_volume >= 0) {
        setVolume(m_volume);
    } else {
        setVolume(1.0);
    }
    qInfo() << "音频输出初始化成功:"
            << "采样率:" << m_sampleRate
            << "声道数:" << m_channels
            << "缓冲区:" << bufferSize << "字节"
            << "设备:" << outputDevice.description();

    m_isInited = true;
    return true;
}
void AudioOutput::cleanup() {
    // 停止定时器
    if (m_fillTimer) {
        m_fillTimer->stop();
        m_fillTimer->deleteLater();
        m_fillTimer = nullptr;
    }

    // 停止音频输出
    if (m_audioSink) {
        disconnect(m_audioSink, nullptr, this, nullptr);

        QAudio::State state = m_audioSink->state();
        if (state == QAudio::ActiveState || state == QAudio::IdleState) {
            m_audioSink->stop();
        }

        m_audioSink->deleteLater();
        m_audioSink = nullptr;
        m_audioIO = nullptr;
    }

    // 清理Sonic处理器
    initSonicProcessor();


    // 重置成员变量
    m_sampleRate = 0;
    m_channels = 0;
    m_bytesPerSample = 0;
    m_lastSampleRate = 0;
    m_lastChannels = 0;
    m_lastFfmpegFormat = AV_SAMPLE_FMT_NONE;
    m_isInited = false;

    qDebug() << "音频输出资源已清理";
}
void AudioOutput::setupConnections() {
    if (!m_audioSink) return;

    // 断开所有现有连接
    disconnect(m_audioSink, nullptr, this, nullptr);

    // 重新连接信号槽
    connect(m_audioSink, &QAudioSink::stateChanged,
            this, &AudioOutput::handleStateChanged);

    connect(m_audioSink, &QAudioSink::stateChanged,
            this, &AudioOutput::onAudioSinkStateChanged);


}











void AudioOutput::setFrameQueue(std::shared_ptr<FrameQueue<AudioFrame>> queue)
{
   // QMutexLocker locker(&m_mutex);
    m_frameQueue = queue;
}

void AudioOutput::setSynchronizer(Synchronizer *sync)
{
   // QMutexLocker locker(&m_mutex);
    m_sync = sync;

}

void AudioOutput::setBitrate(int64_t audioBitrate)
{
    m_audioBitrate  = audioBitrate;
}

void AudioOutput::play()
{
    m_abort.storeRelease(false);

    m_fillTimer->start(40);
    //generateAudioData();

}
// 辅助函数：根据FFmpeg格式获取Qt格式
QAudioFormat::SampleFormat AudioOutput::convertToQtFormat(AVSampleFormat ffmpegFormat) {
    switch (ffmpegFormat) {
    case AV_SAMPLE_FMT_U8:
    case AV_SAMPLE_FMT_U8P:
        return QAudioFormat::UInt8;
    case AV_SAMPLE_FMT_S16:
    case AV_SAMPLE_FMT_S16P:
        return QAudioFormat::Int16;
    case AV_SAMPLE_FMT_S32:
    case AV_SAMPLE_FMT_S32P:
        return QAudioFormat::Int32;
    case AV_SAMPLE_FMT_FLT:
    case AV_SAMPLE_FMT_FLTP:
        return QAudioFormat::Float;
    default:
        qWarning() << "Unsupported audio format:" << ffmpegFormat
                   << ", using Int16 as fallback";
        return QAudioFormat::Int16;
    }
}

qint64 AudioOutput::calculateBytesToWrite() {
    if (!m_audioSink || !m_audioIO || !m_format.isValid()) {
        return 0;
    }

    qint64 bytesFree = m_audioSink->bytesFree();
    if (bytesFree <= 0) {
        m_underruns++;

        // 欠载统计
        static int lastReportTime = 0;
        static int underrunCount = 0;

        underrunCount++;
        int currentTime = QTime::currentTime().second();

        if (currentTime != lastReportTime) {
            if (underrunCount > 0) {
                qDebug() << "Audio underruns in last second:" << underrunCount;
            }
            underrunCount = 0;
            lastReportTime = currentTime;
        }

        return 0;
    }

    // 动态调整写入大小，基于队列中的数据量
    qint64 preferredWriteSize = 0;

    preferredWriteSize = qMin(bytesFree, m_format.bytesForDuration(50000));
    // 确保写入大小是帧大小的整数倍，避免部分帧
    int frameSize = m_format.bytesPerFrame();
    if (frameSize > 0 && preferredWriteSize > frameSize) {
        preferredWriteSize = (preferredWriteSize / frameSize) * frameSize;
    }

    return preferredWriteSize;
}

void AudioOutput::audioDataRequested()
{

}
void AudioOutput::onAudioNotify()
{

}

void AudioOutput::onAudioSinkStateChanged(QAudio::State state)
{
    qDebug() << "Audio sink state changed:" << state;
    emit stateChanged(state);

    switch (state) {
    case QAudio::ActiveState:
        qDebug() << "Audio is active";
        break;
    case QAudio::SuspendedState:
        qDebug() << "Audio is suspended";
        break;
    case QAudio::StoppedState:
        qDebug() << "Audio is stopped";
        break;
    case QAudio::IdleState:
        qDebug() << "Audio is idle";
        // 当音频设备空闲时，继续填充数据
        // if (!m_stopped && !m_paused) {
        //     QTimer::singleShot(0, this, &AudioOutput::fillAudioBuffer);
        // }
        break;
    }
}

void AudioOutput::stop()
{
    m_abort = true;
    m_stopped = true;
    if (m_fillTimer) {
        m_fillTimer->stop();
    }
    //要跨线程
    // if (m_audioSink) {
    //     m_audioSink->stop();
    // }

    m_paused = false;
    qDebug() << "Audio output stopped";
}


void AudioOutput::pause()
{
    m_audioSink->suspend();
    m_stopped = false;
    m_paused = true;
}

bool AudioOutput::setSpeed(double speed)
{
    if (speed < 0.25 || speed > 4.0) {
        qWarning() << "Speed out of range:" << speed;
        return false;
    }
    m_currentSpeed = speed;
    // 更新 Sonic 处理器
    if (m_sonicProcessor) {
        if (!m_sonicProcessor->setSpeed(speed)) {
            qWarning() << "Failed to set speed in Sonic processor";
            return false;
        }
    }

    // // 发出信号
    // emit stateChanged(speed);
    qDebug() << "Playback speed changed to:" << speed;
    return true;
}

void AudioOutput::fillAudioBuffer()
{

    if (!m_audioIO || m_abort.loadAcquire() || !m_sonicProcessor) {
        return;
    }
    // 计算需要的字节数
    qint64 bytesToWrite = calculateBytesToWrite();
    if (bytesToWrite <= 0) {
        return;
    }
    // 计算需要的总float数
    int totalFloatsNeeded = bytesToWrite / sizeof(float);
    if (totalFloatsNeeded <= 0) {
        return;
    }

    // 计算每个声道需要的样本数
    int samplesPerChannelNeeded = totalFloatsNeeded / m_channels;
    if (samplesPerChannelNeeded <= 0) {
        return;
    }

    // 准备缓冲区
    std::vector<float> outputBuffer(totalFloatsNeeded, 0.0f);
    int samplesWritten = 0;  // 已写入的每个声道的样本数


    // 循环填充缓冲区
    while (samplesWritten < samplesPerChannelNeeded ) {
        // 检查Sonic缓冲区是否有数据
        int samplesAvailable = sonicSamplesAvailable(m_sonicProcessor->stream);
        if (samplesAvailable > 0) {
            // 从Sonic读取处理后的数据
            int samplesToRead = qMin(samplesPerChannelNeeded - samplesWritten, samplesAvailable);
            // 根据音频格式使用不同的Sonic读取函数
            int actualSamplesRead = 0;
            float* writePos = outputBuffer.data() + samplesWritten * m_channels;
            switch (m_format.sampleFormat()) {
            case QAudioFormat::Float:  // 32位浮点数
                actualSamplesRead = sonicReadFloatFromStream(
                    m_sonicProcessor->stream,
                    writePos,
                    samplesToRead
                    );
                break;

            // case QAudioFormat::Int16:  // 16位整数
            //     actualSamplesRead = sonicReadShortFromStream(
            //         m_sonicProcessor->stream,
            //         reinterpret_cast<short*>(outputBuffer.data() +
            //                                   totalSamplesWritten * m_channels * m_bytesPerSample),
            //         samplesToRead
            //         );

            //     break;

            // case QAudioFormat::Int32:  // 32位整数
            //     // 需要转换：Sonic输出16位，需要转为32位
            //     {
            //         std::vector<short> tempBuffer(samplesToRead * m_channels);
            //         actualSamplesRead = sonicReadShortFromStream(
            //             m_sonicProcessor->stream,
            //             tempBuffer.data(),
            //             samplesToRead
            //             );

            //         if (actualSamplesRead > 0) {
            //             // 16位 -> 32位转换
            //             const short* src = tempBuffer.data();
            //             int32_t* dst = reinterpret_cast<int32_t*>(
            //                 outputBuffer.data() +
            //                 totalSamplesWritten * m_channels * m_bytesPerSample
            //                 );

            //             for (int i = 0; i < actualSamplesRead * m_channels; i++) {
            //                 dst[i] = static_cast<int32_t>(src[i]) << 16;  // 左移16位
            //             }
            //         }
            //     }
            //     break;

            // case QAudioFormat::UInt8:  // 8位无符号
            // {
            //     std::vector<short> tempBuffer(samplesToRead * m_channels);
            //     actualSamplesRead = sonicReadShortFromStream(
            //         m_sonicProcessor->stream,
            //         tempBuffer.data(),
            //         samplesToRead
            //         );

            //     if (actualSamplesRead > 0) {
            //         // 16位 -> 8位无符号转换
            //         const short* src = tempBuffer.data();
            //         uint8_t* dst = reinterpret_cast<uint8_t*>(
            //             outputBuffer.data() +
            //             totalSamplesWritten * m_channels * m_bytesPerSample
            //             );

            //         for (int i = 0; i < actualSamplesRead * m_channels; i++) {
            //             // 16位有符号 -> 8位无符号
            //             dst[i] = static_cast<uint8_t>((src[i] >> 8) + 128);
            //         }
            //     }
            // }
            // break;

            default:
                // // 默认使用16位
                // actualSamplesRead = sonicReadShortFromStream(
                //     m_sonicProcessor->stream,
                //     reinterpret_cast<short*>(outputBuffer.data() +
                //                               totalSamplesWritten * m_channels * m_bytesPerSample),
                //     samplesToRead
                //     );
                break;
            }

            if (actualSamplesRead > 0) {
                samplesWritten += actualSamplesRead;
                continue;
            }
        }

        // Sonic缓冲区空了，需要处理新的输入帧
        auto frame = m_frameQueue->pop(10);
        if (!frame) {
            break;
        }
        if(frame->isEnd){
            qDebug()<<"结束";
            emit playEnd();
            break;
        }
        // // 更新时间戳
        // timestampManager.update(samplesWritten,
        //     m_currentSpeed,m_sampleRate
        //     );

        double size = m_audioSink->bufferSize() - m_audioSink->bytesFree();
        double bytes_per_second = m_sampleRate * m_channels * m_audioSink->format().bytesPerSample();
        double delay_seconds = size / bytes_per_second;
        double audio_clock = frame->pts_seconds - delay_seconds;
        m_sync->setAudioClock(audio_clock);
        emit audioClockUpdated(audio_clock);
        //qDebug()<<"音频pts"<<frame->pts_seconds;
        // 将数据写入Sonic
        if (frame->dataSize > 0) {
            // 假设队列中的数据已经是16位PCM
            int inputSamples = frame->dataSize  /m_channels/sizeof(float);
            // 写入Sonic进行处理
            sonicWriteFloatToStream(
                m_sonicProcessor->stream,
                reinterpret_cast< float*>(frame->data),
                inputSamples
                );


        }
    }
    // 写入音频设备
    qint64 written = m_audioIO->write(reinterpret_cast<const char*>( outputBuffer.data()), totalFloatsNeeded * sizeof(float));
    m_bytesWritten += written;
    if (written != bytesToWrite) {
        qWarning() << "Audio write mismatch:" << written << "!=" << bytesToWrite;
    }
}
bool AudioOutput::generateAudioData() {

    if (m_abort.loadAcquire()|| !m_sonicProcessor) {
        qDebug()<<"111"<<m_abort.loadAcquire();
        return false;
    }

    // 计算需要多少数据
    qint64 bytesFree = m_audioSink->bytesFree();
    if (bytesFree <= 0) {
        // 没有空间，稍后再试
        QTimer::singleShot(10, this, &AudioOutput::generateAudioData);
        return false;
    }

    // 限制写入大小
    int bytesToWrite = qMin(static_cast<int>(bytesFree), BUFFER_SIZE);
    int samplesToWrite = bytesToWrite / (m_channels * m_bytesPerSample);

    // 准备输出缓冲区
    std::vector<short> outputBuffer(samplesToWrite);
    int totalSamplesWritten = 0;

    // 从帧队列获取音频帧并处理
    while (totalSamplesWritten < samplesToWrite && !m_abort.loadAcquire()) {
        // 获取音频帧
        auto frame = m_frameQueue->pop(100);
        if (!frame) {
            // 没有数据，填充静音
            int remaining = samplesToWrite - totalSamplesWritten;
            memset(outputBuffer.data() + totalSamplesWritten, 0,
                   remaining * sizeof(short));
            totalSamplesWritten = samplesToWrite;

           // emit bufferUnderflow();

            break;
        }

        // 将音频数据转换为 short 数组
        // 假设 frame->data 已经是交错的 16-bit PCM
        const short* inputData = reinterpret_cast<const short*>(frame->data);
        int inputSamples = frame->dataSize / sizeof(short);

        // 处理音频数据
        int samplesProcessed = m_sonicProcessor->processFrame(
            inputData, inputSamples,
            outputBuffer.data() + totalSamplesWritten,
            samplesToWrite - totalSamplesWritten
            );

        // // 更新时间戳
        // timestampManager.update(samplesProcessed, m_currentSpeed,m_sampleRate);
        m_sync->setAudioClock(frame->pts_seconds);
        emit audioClockUpdated(frame->pts_seconds);
        qDebug()<<"调用了m_sync->setAudioClock(timestampManager.getCurrentPts());"<<frame->pts_seconds;
        // 释放音频帧
        //delete frame;


        totalSamplesWritten += samplesProcessed;
    }

    // 写入音频设备
    if (totalSamplesWritten > 0) {
        int bytesWritten = totalSamplesWritten * m_channels *m_bytesPerSample;

        // 写入 QAudioSink
        qint64 written = m_audioIO->write(
            reinterpret_cast<const char*>(outputBuffer.data()),
            bytesWritten
            );

        if (written != bytesWritten) {
            qWarning() << "Failed to write all audio data:"
                       << written << "!=" << bytesWritten;
        }
    }

    // 继续生成更多音频数据
    QTimer::singleShot(0, this, &AudioOutput::generateAudioData);
    return true;
}

qint64 AudioOutput::readFromQueue(QByteArray &buffer, qint64 maxBytes)
{
    if (!m_frameQueue || maxBytes <= 0) {
        return 0;
    }
    qint64 totalRead = 0;
    char* dest = buffer.data();
    //1. 先处理上次未取完的部分
    if (m_partialFrame) {
        //qDebug()<<"先处理上次未取完的部分";
        qint64 remaining = m_partialFrame->dataSize - m_partialFrameOffset;
        qint64 toCopy = qMin(remaining, maxBytes - totalRead);
        //qDebug()<<"toCopy"<<toCopy;
        if (toCopy > 0) {
            std::memcpy(dest + totalRead,
                        m_partialFrame->data + m_partialFrameOffset,
                        toCopy);
            totalRead += toCopy;
            m_partialFrameOffset += toCopy;

            // 如果已经取完整个帧
            if (m_partialFrameOffset >= m_partialFrame->dataSize) {
                m_partialFrame.reset();
                m_partialFrameOffset = 0;
            }else{
                // 部分帧还没取完，但已达到maxBytes限制，直接返回
                return totalRead;
            }
        }
    }
    double tmp_pts = 0.0;
    // 2. 从队列中读取完整帧
    while (totalRead < maxBytes) {
        auto frame = m_frameQueue->pop(100);  // 使用5ms超时
        if (!frame) {
            break;  // 队列为空
        }

        if(tmp_pts == 0){
            tmp_pts = frame->pts_seconds;
        }
        qint64 toCopy = qMin(frame->dataSize, maxBytes - totalRead);
        std::memcpy(dest + totalRead, frame->data, toCopy);
        totalRead += toCopy;
        // 如果当前帧没有完全使用
        if (toCopy < frame->dataSize) {
            m_partialFrame = frame;
            m_partialFrameOffset = toCopy;  // 记录已复制的偏移量
            break;
        }

        // 当前帧已完全使用，继续读取下一帧
    }
    if(tmp_pts!=0){
        m_sync->setAudioClock(tmp_pts);
        emit audioClockUpdated(tmp_pts);
    }

    //qDebug()<<totalRead<<","<<maxBytes;
    return totalRead;
}
void AudioOutput::fillSilence(char* buffer, qint64 bytes) {
    if (bytes <= 0 || !buffer) {
        return;
    }

    // 根据格式填充静音
    switch (m_format.sampleFormat()) {
    case QAudioFormat::UInt8:
        std::memset(buffer, 128, bytes);  // 8位无符号静音值是128
        break;
    case QAudioFormat::Int16:
    case QAudioFormat::Int32:
    case QAudioFormat::Float:
        std::memset(buffer, 0, bytes);  // 有符号和浮点静音值是0
        break;
    default:
        std::memset(buffer, 0, bytes);
        break;
    }
}

bool AudioOutput::initSonicProcessor()
{
    if (m_sonicProcessor) {
        return true;
    }

    m_sonicProcessor = std::make_unique<SonicProcessor>(m_sampleRate, m_channels);
    if (!m_sonicProcessor->setSpeed(m_currentSpeed)) {
        qWarning() << "Failed to set initial speed";
        return false;
    }



    return true;
}


void AudioOutput::setVolume(float volume) {
    //QMutexLocker locker(&m_mutex);
    m_volume = qBound(0.0f, volume, 1.0f);

    QMetaObject::invokeMethod(this, [this]() {
        if (m_audioSink) {
            m_audioSink->setVolume(m_volume);
        }
    });
}

float AudioOutput::volume() const {
    //QMutexLocker locker(&m_mutex);
    if (m_audioSink) {
        return m_audioSink->volume();
    }
    return m_volume;
}

bool AudioOutput::isPlaying() const
{
    return !m_paused&&!m_stopped;
}

bool AudioOutput::isPaused() const
{
    return m_paused&&!m_stopped;
}

bool AudioOutput::isStopped() const
{
    return !m_paused&&m_stopped;
}

void AudioOutput::handleStateChanged(QAudio::State state) {
    emit stateChanged(state);

    switch (state) {
    case QAudio::ActiveState:
        qDebug() << "Audio is active";
        break;
    case QAudio::SuspendedState:
        qDebug() << "Audio is suspended";
        break;
    case QAudio::StoppedState:
        qDebug() << "Audio is stopped";
        break;
    case QAudio::IdleState:
        qDebug() << "Audio is idle";
        break;
    }
}

void AudioOutput::handleErrorOccurred(QAudio::Error error) {
    qWarning() << "Audio error occurred:" << error;
    emit errorOccurred(error);
}
void AudioOutput::testAudioOutput()
{
    if (!m_audioIO) {
        qWarning() << "无法测试: 音频设备未初始化";
        return;
    }

    // 生成1秒的测试音（440Hz正弦波）
    int sampleRate = m_format.sampleRate();
    int channels = m_format.channelCount();
    int bytesPerSample = m_format.bytesPerSample();
    int durationMs = 1000;  // 1秒

    int samplesNeeded = sampleRate * durationMs / 1000;
    int bytesNeeded = samplesNeeded * channels * bytesPerSample;

    QByteArray testData(bytesNeeded, 0);

    // 根据格式生成测试音
    if (m_format.sampleFormat() == QAudioFormat::Int16) {
        qint16* data = reinterpret_cast<qint16*>(testData.data());
        for (int i = 0; i < samplesNeeded * channels; i++) {
            float t = (float)i / sampleRate;
            float sample = sin(2 * 3.14159265f * 440.0f * t) * 0.5f;  // 440Hz正弦波
            data[i] = static_cast<qint16>(sample * 32767);
        }
    }

    qint64 written = m_audioIO->write(testData);
    qDebug() << "测试音频: 写入" << written << "/" << bytesNeeded << "字节";

    if (written != bytesNeeded) {
        qWarning() << "测试音频写入失败!";
    }
}
void AudioOutput::printAudioFormatInfo() {
    qDebug() << "=== 音频格式详细信息 ===";
    qDebug() << "采样率:" << m_format.sampleRate() << "Hz";
    qDebug() << "声道数:" << m_format.channelCount();
    qDebug() << "采样格式枚举值:" << m_format.sampleFormat();

    // 计算每帧大小
    int bytesPerSample = 0;
    switch (m_format.sampleFormat()) {
    case QAudioFormat::UInt8:
        qDebug() << "采样格式: 8位无符号整数";
        bytesPerSample = 1;
        break;
    case QAudioFormat::Int16:
        qDebug() << "采样格式: 16位有符号整数";
        bytesPerSample = 2;
        break;
    case QAudioFormat::Int32:
        qDebug() << "采样格式: 32位有符号整数";
        bytesPerSample = 4;
        break;
    case QAudioFormat::Float:
        qDebug() << "采样格式: 32位浮点数";
        bytesPerSample = 4;
        break;
    default:
        qDebug() << "采样格式: 未知 (" << m_format.sampleFormat() << ")";
        bytesPerSample = 2;
        break;
    }

    int bytesPerFrame = bytesPerSample * m_format.channelCount();
    int bytesPerSecond = bytesPerFrame * m_format.sampleRate();

    qDebug() << "每样本字节数:" << bytesPerSample;
    qDebug() << "每帧字节数:" << bytesPerFrame;
    qDebug() << "每秒字节数:" << bytesPerSecond << "字节/秒";
    qDebug() << "  每秒数据量:" << bytesPerSecond / 1024 << "KB/秒";
    qDebug() << "100ms数据量:" << bytesPerSecond / 10 << "字节";
    qDebug() << "10ms数据量:" << bytesPerSecond / 100 << "字节";
    qDebug() << "======================";
}

// void AudioOutput::run()
// {
//     init(m_sampleRate,m_channels,m_ffmpegFormat);
//     m_stopped = false;
//     m_paused = false;
//     // m_fillTimer = new QTimer();
//     // m_fillTimer->setTimerType(Qt::PreciseTimer);
//     // m_fillTimer->setInterval(5);  // 5ms填充间隔
//     // connect(m_fillTimer, &QTimer::timeout, this, &AudioOutput::fillAudioBuffer);

//     // 启动事件循环

//     // if (m_fillTimer) {
//     //     m_fillTimer->start();
//     // }
//     exec();
// }

AudioOutput::SonicProcessor::SonicProcessor(int sampleRate, int channels): sampleRate(sampleRate), channels(channels) {
    stream = sonicCreateStream(sampleRate, channels);
    if (stream) {
        sonicSetQuality(stream, 1);  // 高质量
    }
}

AudioOutput::SonicProcessor::~SonicProcessor()
{
    if (stream) {
        sonicDestroyStream(stream);
    }
}

bool AudioOutput::SonicProcessor::setSpeed(double speed)
{
    if (!stream) return false;

    if (speed < 0.25 || speed > 4.0) {
        return false;
    }

    sonicSetSpeed(stream, static_cast<float>(speed));
    return true;
}

bool AudioOutput::SonicProcessor::setPitch(double pitch)
{
    return true;
}

int AudioOutput::SonicProcessor::processFrame(const short *input, int inputSamples, short *output, int outputCapacity)
{
    if (!stream || inputSamples <= 0) {
        return 0;
    }

    // 写入输入数据
    sonicWriteShortToStream(stream, input, inputSamples);

    // 读取处理后的数据
    int outputSamples = sonicReadShortFromStream(stream, output, outputCapacity);

    return outputSamples;
}

int AudioOutput::SonicProcessor::samplesAvailable() const
{
    return sonicSamplesAvailable(stream);
}


