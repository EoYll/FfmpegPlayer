#include "mediainfo.h"

MediaInfo::MediaInfo(QObject *parent)
    : QObject{parent}
{}



AVCodecParameters *MediaInfo::videoStreamParameters()
{
    return m_videoStreamParameters;
}

AVCodecParameters *MediaInfo::audioStreamParameters()
{
    return m_audioStreamParameters;
}

void MediaInfo::setVideoStreamParameters(AVCodecParameters *param)
{
    m_videoStreamParameters = param;

}

void MediaInfo::setAudioStreamParameters(AVCodecParameters *param)
{
    m_audioStreamParameters = param;
}


bool MediaInfo::hasVideo() const {
    return !videoCodec.isEmpty() && videoWidth > 0;
}
bool MediaInfo::hasAudio() const {
    return !audioCodec.isEmpty() && sampleRate > 0;
}
QString MediaInfo::getResolution() const {
    return hasVideo() ? QString("%1x%2").arg(videoWidth).arg(videoHeight) : "N/A";
}
QString MediaInfo::getDurationString() const {
    // 将秒转换为 HH:MM:SS 格式
    int totalSeconds = static_cast<int>(totalDuration);
    int hours = totalSeconds / 3600;
    int minutes = (totalSeconds % 3600) / 60;
    int seconds = totalSeconds % 60;
    return QString("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}
