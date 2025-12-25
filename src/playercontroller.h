#ifndef PLAYERCONTROLLER_H
#define PLAYERCONTROLLER_H

#include <QObject>
#include"core/playerengine.h"
#include<QVideoFrame>
class PlayerController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(PlayerEngine* engine READ engine WRITE setEngine NOTIFY engineChanged)
    Q_PROPERTY(qint64 position READ position WRITE setPosition NOTIFY positionChanged)
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged )
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    // Q_PROPERTY(bool isFullscreen READ isFullscreen WRITE setFullscreen NOTIFY fullscreenChanged)
    // Q_PROPERTY(QString currentFile READ currentFile NOTIFY fileChanged)
    // Q_PROPERTY(PlaylistModel* playlist READ playlist NOTIFY playlistChanged)
    // Q_PROPERTY(QVariant windowRect READ windowRect WRITE setWindowRect NOTIFY windowRectChanged)
    // ... 其他属性
public:
    explicit PlayerController(QObject *parent = nullptr);
    ~PlayerController();
    enum PlayerState {
        StoppedState,
        PlayingState,
        PausedState,
        FadingInState,
        FadingOutState
    };
    Q_ENUM(PlayerState)
    PlayerEngine* engine()const;
    qint64 position()const;
    qint64 duration()const;
    bool playing()const;
    // QML可调用的方法
    Q_INVOKABLE void open(const QUrl &url);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void skipBack(qint64 position);
    Q_INVOKABLE void skipForward(qint64 position);
    Q_INVOKABLE void setSpeed(double speed);
    // ... 其他方法

signals:
    void engineChanged();
    void positionChanged();
    void durationChanged();
    void playingChanged();
    void stateChanged(PlayerState state);
    void showInformation(QString Info);
public slots:
    void setEngine(PlayerEngine* engine);
    void setPosition(qint64 position);
    void setPlaying(bool playing);

private:
    PlayerEngine* m_engine = nullptr;

    bool m_playing = false;

};

#endif // PLAYERCONTROLLER_H
