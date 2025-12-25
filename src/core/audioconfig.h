#ifndef AUDIOCONFIG_H
#define AUDIOCONFIG_H

#include <QObject>

class AudioConfig : public QObject
{
    Q_OBJECT
public:
    explicit AudioConfig(QObject *parent = nullptr);

signals:
};

#endif // AUDIOCONFIG_H
