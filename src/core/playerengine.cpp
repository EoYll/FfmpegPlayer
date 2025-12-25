#include "playerengine.h"
#include<QFile>
PlayerEngine::PlayerEngine(QObject *parent)
    : QObject{parent}
{
    m_mediaInfo = new MediaInfo(this);
    avgFpsTimer = new QTimer();


    m_demuxerThread = new QThread();
    m_demuxer = new Demuxer();
    m_demuxer->moveToThread(m_demuxerThread);
    connect(m_demuxer, &Demuxer::finished, m_demuxerThread, &QThread::quit);
    connect(m_demuxer, &Demuxer::finished, m_demuxer, &QObject::deleteLater);
    connect(m_demuxerThread, &QThread::finished, m_demuxerThread, &QObject::deleteLater);
    m_demuxerThread->start();

    m_audioPacketQueue = std::make_shared<PacketQueue<AVPacket>>(512);
    m_videoPacketQueue = std::make_shared<PacketQueue<AVPacket>>(256);
    m_demuxer->setAudioPacketQueue(m_audioPacketQueue);
    m_demuxer->setVideoPacketQueue(m_videoPacketQueue);
    m_audioFrameQueue = std::make_shared<FrameQueue<AudioFrame>>(audioFrameSize);
    m_videoFrameQueue = std::make_shared<FrameQueue<VideoFrame>>(videoFrameSize);

    m_synchronizer = new Synchronizer(this);

    m_audioDecoderThread = new QThread();
    m_audioDecoder = new AudioDecoder();
    m_audioDecoder->moveToThread(m_audioDecoderThread);
    connect(m_audioDecoder, &AudioDecoder::finished, m_audioDecoderThread, &QThread::quit);
    connect(m_audioDecoder, &AudioDecoder::finished, m_audioDecoder, &QObject::deleteLater);
    connect(m_audioDecoderThread, &QThread::finished, m_audioDecoderThread, &QObject::deleteLater);
    m_audioDecoderThread->start();


    m_videoDecoderThread = new QThread();
    m_videoDecoder = new VideoDecoder();
    m_videoDecoder->moveToThread(m_videoDecoderThread);
    connect(m_videoDecoder, &VideoDecoder::finished, m_videoDecoderThread, &QThread::quit);
    connect(m_videoDecoder, &VideoDecoder::finished, m_videoDecoder, &QObject::deleteLater);
    connect(m_videoDecoderThread, &QThread::finished, m_videoDecoderThread, &QObject::deleteLater);
    m_videoDecoderThread->start();


    m_audioOutputThread = new QThread();
    m_audioOutput = new AudioOutput();
    m_audioOutput->moveToThread(m_audioOutputThread);
    connect(m_audioOutput, &AudioOutput::finished, m_audioOutputThread, &QThread::quit);
    connect(m_audioOutput, &AudioOutput::finished, m_audioOutput, &QObject::deleteLater);
    connect(m_audioOutputThread, &QThread::finished, m_audioOutputThread, &QObject::deleteLater);
    connect(m_audioOutput,&AudioOutput::audioClockUpdated,this,&PlayerEngine::positionChanged);
    m_audioOutputThread->start();


    m_videoRendererThread = new QThread();
    m_videoRenderer = new VideoRenderer();
    m_videoRenderer->moveToThread(m_videoRendererThread);
    QObject::connect(m_videoRenderer, &VideoRenderer::finished, m_videoRendererThread, &QThread::quit);
    QObject::connect(m_videoRenderer, &VideoRenderer::finished, m_videoRenderer, &QObject::deleteLater);
    QObject::connect(m_videoRendererThread, &QThread::finished, m_videoRendererThread, &QObject::deleteLater);
    m_videoRendererThread->start();

    // connect(m_audioOutput, &AudioOutput::audioClockUpdated,
    //         this, &PlayerEngine::onAudioClockUpdated);
    // connect(m_audioOutput, &AudioOutput::stateChanged,
    //         this, &PlayerEngine::onAudioStateChanged);

    connect(m_videoRenderer,&VideoRenderer::frameReady,this,&PlayerEngine::frameReady);


    connect(m_audioOutput,&AudioOutput::playEnd,this,&PlayerEngine::pause);

    connect(avgFpsTimer,&QTimer::timeout,this,&PlayerEngine::readFrame);
}

PlayerEngine::~PlayerEngine()
{
    // if (m_audioOutput) {
    //     // 1. 发送停止信号
    //     QMetaObject::invokeMethod(m_audioOutput, [=](){
    //         m_audioOutput->stop();
    //     }, Qt::BlockingQueuedConnection);

    //     // 2. 退出线程
    //     if (m_audioOutputThread && m_audioOutputThread->isRunning()) {
    //         m_audioOutputThread->quit();

    //         // 等待线程退出，设置超时（3秒）
    //         if (!m_audioOutputThread->wait(3000)) {
    //             // 超时后强制终止（谨慎使用，可能导致资源泄漏）
    //             m_audioOutputThread->terminate();
    //             m_audioOutputThread->wait();
    //         }
    //     }

    //     // 3. 安全删除对象
    //     m_audioOutput->deleteLater();
    //     m_audioOutput = nullptr;
    //     qDebug()<<"m_audioOutput"<<"被delete";
    // }
    // // 确保对象在正确的线程中析构
    // if (m_videoRenderer) {
    //     // 1. 发送停止信号
    //     QMetaObject::invokeMethod(m_videoRenderer, [=](){
    //         m_videoRenderer->stop();
    //     }, Qt::BlockingQueuedConnection);

    //     // 2. 退出线程
    //     if (m_videoRendererThread && m_videoRendererThread->isRunning()) {
    //         m_videoRendererThread->quit();

    //         // 等待线程退出，设置超时（3秒）
    //         if (!m_videoRendererThread->wait(3000)) {
    //             // 超时后强制终止（谨慎使用，可能导致资源泄漏）
    //             m_videoRendererThread->terminate();
    //             m_videoRendererThread->wait();
    //         }
    //     }
    //     // 3. 安全删除对象
    //     m_videoRenderer->deleteLater();
    //     m_videoRenderer = nullptr;
    //     qDebug()<<"m_videoRenderer"<<"被delete";
    // }

    // if (m_videoDecoder) {
    //     // 1. 发送停止信号
    //     QMetaObject::invokeMethod(m_videoDecoder, [=](){
    //         m_videoDecoder->stop();
    //     }, Qt::BlockingQueuedConnection);

    //     // 2. 退出线程
    //     if (m_videoDecoderThread && m_videoDecoderThread->isRunning()) {
    //         m_videoDecoderThread->quit();

    //         // 等待线程退出，设置超时（3秒）
    //         if (!m_videoDecoderThread->wait(3000)) {
    //             // 超时后强制终止（谨慎使用，可能导致资源泄漏）
    //             m_videoDecoderThread->terminate();
    //             m_videoDecoderThread->wait();
    //         }
    //     }

    //     // 3. 安全删除对象
    //     m_videoDecoder->deleteLater();
    //     m_videoDecoder = nullptr;
    //     qDebug()<<"m_videoDecoder"<<"被delete";
    // }
    // if (m_audioDecoder) {
    //     // 1. 发送停止信号
    //     QMetaObject::invokeMethod(m_audioDecoder, [=](){
    //         m_audioDecoder->stop();
    //     }, Qt::BlockingQueuedConnection);

    //     // 2. 退出线程
    //     if (m_audioDecoderThread && m_audioDecoderThread->isRunning()) {
    //         m_audioDecoderThread->quit();

    //         // 等待线程退出，设置超时（3秒）
    //         if (!m_audioDecoderThread->wait(3000)) {
    //             // 超时后强制终止（谨慎使用，可能导致资源泄漏）
    //             m_audioDecoderThread->terminate();
    //             m_audioDecoderThread->wait();
    //         }
    //     }

    //     // 3. 安全删除对象
    //     m_audioDecoder->deleteLater();
    //     m_audioDecoder = nullptr;
    //     qDebug()<<"m_audioDecoder"<<"被delete";
    // }





}

MediaInfo *PlayerEngine::mediaInfo() const
{
    return m_mediaInfo;
}

qint64 PlayerEngine::position() const
{
    if(m_synchronizer){
        return m_synchronizer->getAudioClock();
    }
    return 0;
}

qint64 PlayerEngine::duration() const
{
    if(m_mediaInfo){
        return m_mediaInfo->audioDuration;
    }
    return 0;
}



AudioOutput *PlayerEngine::audioOutput()const
{
    return m_audioOutput;
}

VideoRenderer *PlayerEngine::videoRenderer()const
{
    return m_videoRenderer;
}

void PlayerEngine::open(const QUrl &url)
{
    // 1. 验证URL有效性
    if (!url.isValid() || url.isEmpty()) {
        emit showInformation("无效的URL");
        return;
    }

    QString urlStr = url.toString();
    isNetworkStream = false;
    QString targetPath;  // 用于openLocalFile的参数

    // 2. 判断媒体类型
    if (url.isLocalFile()) {
        // 本地文件（包括file://协议和直接路径）
        targetPath = url.toLocalFile();

        // 验证文件是否存在
        if (!QFile::exists(targetPath)) {
            emit showInformation("文件不存在：" + targetPath);
            return;
        }

        // 保存文件路径
        m_url = targetPath;
    } else if (urlStr.startsWith("rtmp://") ||
               urlStr.startsWith("rtsp://") ||
               urlStr.startsWith("http://") ||
               urlStr.startsWith("https://") ||
               urlStr.startsWith("mms://") ||
               urlStr.startsWith("rtmps://") ||
               urlStr.startsWith("rtsps://")) {
        // 网络流
        isNetworkStream = true;
        targetPath = urlStr;  // 传入完整网络URL
        m_url = urlStr;  // 保存完整URL
    } else {
        // 其他未知格式
        emit showInformation("不支持的媒体格式：" + urlStr);
        return;
    }
    stop();
    initDemuxer();
    QMetaObject::invokeMethod(m_demuxer, [=, isNetworkStream = isNetworkStream]() {
        bool success = false;

        if (isNetworkStream) {
            // 打开网络流
            success = m_demuxer->openStream(targetPath);
        } else {
            // 打开本地文件
            success = m_demuxer->openLocalFile(targetPath);

        }

        // 4. 处理打开结果
        if (!success) {
            QString errorType = isNetworkStream ? "网络流" : "文件";
            emit showInformation(QString("%1打开失败：%2").arg(errorType, targetPath));
            return;
        } /*else {
            // 可添加成功后的处理逻辑
            emit mediaOpened(isNetworkStream, targetPath);
        }*/
    }, Qt::BlockingQueuedConnection);
    emit PlayerEngine::durationChanged(m_mediaInfo->audioDuration);
    // 2. 打开成功后，从 Demuxer 获取媒体信息
    if(!isNetworkStream){
        m_synchronizer->setTargetFps(m_mediaInfo->videoBitrate);
    }
    if(!isAudioInited){
        //初始化音频播放
        if(!initAudioOutput()){
            emit showInformation("音频播放初始化失败！");
            return;
        }else{
            isAudioInited = true;
        }
    }
    if(!isVideoInited){
        if(!initVideoOutput()){
            emit showInformation("视频播放初始化失败！");
            return;
        }else{
            isVideoInited = true;
        }
    }

    //3. 根据获取到的流信息，创建相应的解码器
    if (m_mediaInfo->hasVideo()) {
        initVideoDecoder();
    }
    //音频流同理...
    if (m_mediaInfo->hasAudio()) {
        initAudioDecoder();
    }
    // 4. 启动 Demuxer 的读取循环
    QMetaObject::invokeMethod(m_demuxer,[=](){
        m_demuxer->start();
    },Qt::QueuedConnection);

    //预加载
    QMetaObject::invokeMethod(m_videoRenderer,[=](){
        m_videoRenderer->preload();
    },Qt::QueuedConnection);

}

void PlayerEngine::play()
{
    if(m_url == QString()){
        emit showInformation("未选择音视频文件！");
        return;
    }
    if(m_mediaInfo->hasAudio()){
        QMetaObject::invokeMethod(m_audioOutput,[=](){
            m_audioOutput->play();
        },Qt::QueuedConnection);
    }
    if(m_mediaInfo->hasVideo()){
        QMetaObject::invokeMethod(m_videoRenderer,[=](){
            m_videoRenderer->play();
        },Qt::QueuedConnection);

        m_state = PlayerState::PlayingState;
        emit stateChanged(m_state);
    }
    avgFpsTimer->start(int(1000.0/av_q2d(m_mediaInfo->frameRate)));
}

void PlayerEngine::pause()
{
    if(m_url == QString()){
        emit showInformation("未选择音视频文件！");
        return;
    }
    m_audioOutput->m_abort.storeRelease(true);
    m_videoRenderer->m_abort.storeRelease(true);
    m_state = PlayerState::PausedState;
    emit stateChanged(m_state);
}

void PlayerEngine::stop()
{

    m_audioOutput->m_abort.storeRelease(true);
    m_videoRenderer->m_abort.storeRelease(true);
    m_audioDecoder->m_abort.storeRelease(true);
    m_videoDecoder->m_abort.storeRelease(true);
    m_demuxer->m_abort.storeRelease(true);
    m_state = PlayerState::PausedState;
    emit stateChanged(m_state);
    queueClear();
}

void PlayerEngine::seek(qint64 position)
{
    if(m_url == QString()){
        emit showInformation("未选择音视频文件！");
        return;
    }
    m_audioPacketQueue->clear();
    m_videoPacketQueue->clear();
    m_audioFrameQueue->clear();
    m_videoFrameQueue->clear();
    m_demuxer->m_abort.storeRelease(true);
    m_audioDecoder->m_abort.storeRelease(true);
    m_videoDecoder->m_abort.storeRelease(true);
    QMetaObject::invokeMethod(m_audioDecoder,[=](){
        m_audioDecoder->flush();
    },Qt::BlockingQueuedConnection);
    QMetaObject::invokeMethod(m_videoDecoder,[=](){
        m_videoDecoder->flush();
    },Qt::BlockingQueuedConnection);

    QMetaObject::invokeMethod(m_demuxer,[=](){
        m_demuxer->seek(position);
        m_demuxer->start();
    },Qt::QueuedConnection);
    QMetaObject::invokeMethod(m_audioDecoder,[=](){
        m_audioDecoder->start();
    },Qt::QueuedConnection);
    QMetaObject::invokeMethod(m_videoDecoder,[=](){
        m_videoDecoder->start();
    },Qt::QueuedConnection);
    m_synchronizer->setAudioClock(position);
}

void PlayerEngine::queueClear()
{
    m_audioPacketQueue->reset();
    m_videoPacketQueue->reset();
    m_audioFrameQueue->reset();
    m_videoFrameQueue->reset();

}

Q_INVOKABLE void PlayerEngine::setVideoSink(QVideoSink *videoSink)
{
    //qDebug()<<"调用了setVideoSink";
    m_videoSink = videoSink;
    m_videoRenderer->setVideoSink(videoSink);
}

void PlayerEngine::setSpeed(double speed)
{
    m_audioFrameQueue->setSize((int)(audioFrameSize*speed));
    m_videoFrameQueue->setSize((int)(videoFrameSize*speed));
    m_synchronizer->setSpeed(speed);
    QMetaObject::invokeMethod(m_audioOutput,[=](){
        m_audioOutput->setSpeed(speed);
    },Qt::QueuedConnection);
    QMetaObject::invokeMethod(m_videoRenderer,[=](){
        m_videoRenderer->setSpeed(speed);
    },Qt::QueuedConnection);

}


void PlayerEngine::onDemuxerFinished()
{

}

void PlayerEngine::onVideoFrameReady(const VideoFrame &frame)
{

}

void PlayerEngine::onAudioFrameReady(const AudioFrame &frame)
{

}

void PlayerEngine::onAudioStateChanged()
{

}

void PlayerEngine::onAudioClockUpdated()
{

}

void PlayerEngine::onAudioError()
{

}

void PlayerEngine::frameReady(QVideoFrame vf,double pts_seconds)
{
    //m_videoSink->setVideoFrame(vf);
    videoFrameQueue.push(vf);
    //qDebug()<<"发过来的视频帧pts"<<pts_seconds;
        // m_videoSink->setVideoFrame(vf);
}
void PlayerEngine::readFrame(){
    if(!videoFrameQueue.empty()){
        m_videoSink->setVideoFrame(videoFrameQueue.front());
        videoFrameQueue.pop();
    }
}


void PlayerEngine::startDemuxing()
{

}

void PlayerEngine::startDecoding()
{

}

bool PlayerEngine::initDemuxer()
{
    QMetaObject::invokeMethod(m_demuxer, [=]() {
        m_demuxer->setMediaInfo(m_mediaInfo);
    }, Qt::QueuedConnection);
    return true;
}

bool PlayerEngine::initAudioDecoder()
{
    QMetaObject::invokeMethod(m_audioDecoder, [=]() {
        m_audioDecoder->init(m_mediaInfo->audioStreamParameters());
        m_audioDecoder->setPacketQueue(m_audioPacketQueue);
        m_audioDecoder->setFrameQueue(m_audioFrameQueue);
        m_audioDecoder->setTimeBase(m_mediaInfo->audioTimeBase);
        m_audioDecoder->start();
    }, Qt::QueuedConnection);
    return true;
}

bool PlayerEngine::initVideoDecoder()
{
    QMetaObject::invokeMethod(m_videoDecoder, [=]() {
        m_videoDecoder->init(m_mediaInfo->videoStreamParameters());

        m_videoDecoder->setPacketQueue(m_videoPacketQueue); // 告诉解码器从哪个队列取数据
        m_videoDecoder->setFrameQueue(m_videoFrameQueue);
        m_videoDecoder->setTimeBase(m_mediaInfo->videoTimeBase);
        m_videoDecoder->start();
    }, Qt::QueuedConnection);
    return true;
}

PlayerEngine::PlayerState PlayerEngine::state() const
{
    return PlayingState;
}
bool PlayerEngine::initAudioOutput() {
    if (!m_mediaInfo->hasAudio()) {
        qInfo() << "No audio stream, skipping audio output initialization";
        return true;
    }

    // 创建音频输出
    QMetaObject::invokeMethod(m_audioOutput, [=]() {
        m_audioOutput->init(m_mediaInfo->sampleRate, m_mediaInfo->channels,
                            m_mediaInfo->sampleFormat);
        // 设置帧队列
        m_audioOutput->setFrameQueue(m_audioFrameQueue);

        // 设置同步器
        if (m_synchronizer) {
            m_audioOutput->setSynchronizer(m_synchronizer);
        }

        m_audioOutput->setBitrate(m_mediaInfo->audioBitrate);

        m_audioOutput->setVolume(1.0);
        m_audioOutput->printAudioFormatInfo();
        connect(m_audioOutput, &AudioOutput::stateChanged, this,
                &PlayerEngine::onAudioStateChanged);
        connect(m_audioOutput, &AudioOutput::errorOccurred, this,
                &PlayerEngine::onAudioError);
    }, Qt::QueuedConnection);

    // 连接信号


    qInfo() << "Audio output initialized successfully";

    return true;
}

bool PlayerEngine::initVideoOutput()
{
    // 初始化视频渲染器
    QMetaObject::invokeMethod(m_videoRenderer,[=](){
        m_videoRenderer->init(isNetworkStream);
        m_videoRenderer-> setTargetFrameRate(av_q2d( m_mediaInfo->frameRate));
        m_videoRenderer->setFrameQueue(m_videoFrameQueue);
        m_videoRenderer->setSynchronizer(m_synchronizer);

    });
    qInfo() << "m_videoRenderer  initialized successfully";
    //m_videoRenderer->setDisplayWidget(m_videoWidget);  // 假设有一个QWidget用于显示视频
    //m_videoRenderer->play();
    return true;
}
