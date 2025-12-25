#ifndef VIDEOFRAME_H
#define VIDEOFRAME_H
#include <qobject.h>
extern "C" {
#include <libavcodec/avcodec.h>    // 编解码核心库（最常用）
#include <libavformat/avformat.h>  // 格式处理核心库
#include <libavutil/avutil.h>      // 工具函数库
#include <libswscale/swscale.h>    // 图像缩放和色彩转换
#include <libavfilter/avfilter.h>  // 滤镜处理
#include <libavdevice/avdevice.h>  // 设备输入输出
}
class VideoFrame:public QObject
{

public:
    // 1. 图像尺寸
    int width = 0;          // 图像宽度（像素）
    int height = 0;         // 图像高度（像素）
    int buffer_size;
    AVPixelFormat format;

    // 3. 时间信息
    double pts_seconds = 0.0;       // 显示时间戳（秒）
    double duration = 0.0;  // 帧持续时间（秒）
    int64_t ptsRaw = 0;     // 原始时间戳（time_base单位）

    // 4. 帧类型
    bool keyFrame = false;  // 是否为关键帧
    int pictureType = 0;      // AV_PICTURE_TYPE_I/P/B等

    // 5. 图像数据指针
    // 对于YUV420P：3个平面
    uint8_t* dataY = nullptr;  // Y平面
    uint8_t* dataU = nullptr;  // U平面
    uint8_t* dataV = nullptr;  // V平面

    // 6. 行对齐（stride）
    int strideY = 0;  // Y平面的行字节数
    int strideU = 0;  // U平面的行字节数
    int strideV = 0;  // V平面的行字节数
    // 图像数据
    uint8_t* data[4];            // 图像数据指针（YUV格式通常有3-4个平面）
    int linesize[4];             // 每行字节数
    bool isEnd = false;
    // 构造函数
    VideoFrame(QObject* parent = nullptr);
    ~VideoFrame(){

    };

};

#endif // VIDEOFRAME_H
