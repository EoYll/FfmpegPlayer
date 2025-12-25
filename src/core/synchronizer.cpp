#include "synchronizer.h"
#include<QDebug>
Synchronizer::Synchronizer(QObject *parent) : QObject{parent} {
}

Synchronizer::~Synchronizer()
{
    qDebug()<<"m_synchronizer"<<"被delete";
}

void Synchronizer::setSyncMode(SyncMode mode) {
    QMutexLocker locker(&m_mutex);
    m_mode = mode;
}

void Synchronizer::setAudioClock(double pts) {
    QMutexLocker locker(&m_mutex);
    m_audioClock = pts;
}

void Synchronizer::setVideoClock(double pts) {
    QMutexLocker locker(&m_mutex);
    m_videoClock = pts;
}

double Synchronizer::getAudioClock() const {
    QMutexLocker locker(&m_mutex);
    return m_audioClock;
}

double Synchronizer::getVideoClock() const {
    QMutexLocker locker(&m_mutex);
    return m_videoClock;
}

double Synchronizer::getMasterClock() const {
    QMutexLocker locker(&m_mutex);
    switch (m_mode) {
    case SyncToAudio:
        return m_audioClock;
    case SyncToVideo:
        return m_videoClock;
    case SyncToExternal:
        return m_externalClock;
    default:
        return 0.0;
    }
}

void Synchronizer::setTargetFps(int targetFps)
{
    QMutexLocker locker(&m_mutex);
    m_targetFps = targetFps;
}

int Synchronizer::getTargetFps() const
{
    QMutexLocker locker(&m_mutex);
    return m_targetFps;
}

void Synchronizer::setExternalClock(double clock) {
    QMutexLocker locker(&m_mutex);
    m_externalClock = clock;
}

double Synchronizer::getExternalClock() const {
    QMutexLocker locker(&m_mutex);
    return m_externalClock;
}

void Synchronizer::setSpeed(double speed)
{
    QMutexLocker locker(&m_mutex);
    m_speed = speed;
    base_pts_seconds = m_audioClock;
}

double Synchronizer::getCurrentClock() const
{
    QMutexLocker locker(&m_mutex);
    return base_pts_seconds+( m_audioClock-base_pts_seconds)/m_speed;
}

double Synchronizer::getBaseTimePts() const
{
    QMutexLocker locker(&m_mutex);
    return base_pts_seconds;

}
