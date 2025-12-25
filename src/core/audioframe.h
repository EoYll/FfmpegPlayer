#ifndef AUDIOFRAME_H
#define AUDIOFRAME_H
#include <libavformat/avformat.h>
class AudioFrame
{
public:
    AudioFrame();
    int channels;                // 声道数
    int sampleRate;              // 采样率
    int nbSamples;               // 采样点数
    double pts_seconds;                  // 时间戳（秒）
    uint8_t *data = nullptr;               // 音频数据
    int dataSize;                // 数据大小
    AVSampleFormat sampleFormat; // 采样格式
    double duration;             // 时长（秒）
    bool isPlanar;
    bool isEnd = false;
    ~AudioFrame(){
        delete[] data;
    };
};
#endif // AUDIOFRAME_H
