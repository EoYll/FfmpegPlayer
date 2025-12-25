#ifndef FRAMEQUEUE_H
#define FRAMEQUEUE_H

#include <QObject>
#include<QMutexLocker>
#include<QMutex>
#include<QWaitCondition>
#include<QQueue>
#include <memory>
#include <qdebug.h>
template<typename T>
class FrameQueue
{

public:
    FrameQueue(int maxSize = 100)
        : m_maxSize(maxSize)
        , m_abort(false) {
    }
    ~FrameQueue() {
        abort();  // 确保唤醒所有等待的线程
        qDebug()<<"FrameQueue"<<"清空";
    }
    bool push(std::shared_ptr<T> frame, int timeoutMs = -1) {
        QMutexLocker locker(&m_mutex);
        while (m_queue.size() >= m_maxSize && !m_abort) {
            if (timeoutMs == 0) {
                return false;  // 非阻塞模式，队列已满
            } else if (timeoutMs > 0) {
                if (!m_notFull.wait(&m_mutex, static_cast<unsigned long>(timeoutMs))) {
                    return false;  // 超时
                }
            } else {
                m_notFull.wait(&m_mutex);
            }
        }

        if (m_abort) {
            return false;
        }

        m_queue.enqueue(frame);
        m_notEmpty.wakeOne();  // 只唤醒一个等待线程，提高效率
        return true;
    }
    std::shared_ptr<T> pop(int timeoutMs = -1) {
        QMutexLocker locker(&m_mutex);

        // 等待条件
        while (m_queue.isEmpty() && !m_abort) {
            if (timeoutMs == 0) {
                // 非阻塞模式
                return nullptr;
            } else if (timeoutMs > 0) {
                // 带超时等待
                if (!m_notEmpty.wait(&m_mutex, static_cast<unsigned long>(timeoutMs))) {
                    return nullptr;  // 超时
                }
            } else {
                // 无限等待（默认行为）
                m_notEmpty.wait(&m_mutex);
            }
        }

        if (m_abort) {
            return nullptr;
        }

        // 取出元素
        std::shared_ptr<T> frame  = m_queue.dequeue();
        m_notFull.wakeOne();  // 只唤醒一个等待线程
        return frame ;
    }
    std::shared_ptr<T> peek(int timeoutMs = -1) {
        QMutexLocker locker(&m_mutex);

        // 等待条件
        while (m_queue.isEmpty() && !m_abort) {
            if (timeoutMs == 0) {
                // 非阻塞模式
                return nullptr;
            } else if (timeoutMs > 0) {
                // 带超时等待
                if (!m_notEmpty.wait(&m_mutex, static_cast<unsigned long>(timeoutMs))) {
                    return nullptr;  // 超时
                }
            } else {
                // 无限等待（默认行为）
                m_notEmpty.wait(&m_mutex);
            }
        }

        if (m_abort) {
            return nullptr;
        }
        return m_queue.front();

    }
    void abort() {
        QMutexLocker locker(&m_mutex);
        m_abort = true;
        m_notEmpty.wakeAll();
        m_notFull.wakeAll();
    }
    void clear() {
        QMutexLocker locker(&m_mutex);
        m_queue.clear();
        m_notFull.wakeAll();
    }
    int size() const {
        QMutexLocker locker(&m_mutex);
        return m_queue.size();
    }


    bool isEmpty() const {
        QMutexLocker locker(&m_mutex);
        return m_queue.isEmpty();
    }


    bool isAborted() const {
        QMutexLocker locker(&m_mutex);
        return m_abort;
    }
    void setSize(int size){
        QMutexLocker locker(&m_mutex);
        m_maxSize = size;
    }
    void reset() {
        QMutexLocker locker(&m_mutex);
        m_abort = false;
        m_queue.clear();
        m_notFull.wakeAll();
    }
private:
    QQueue<std::shared_ptr<T>> m_queue;
    int m_maxSize;
    mutable QMutex m_mutex;
    QWaitCondition m_notEmpty;
    QWaitCondition m_notFull;
    bool m_abort;
};

#endif // FRAMEQUEUE_H
