#include "playercontroller.h"

PlayerController::PlayerController(QObject *parent)
    : QObject{parent}
{
    m_engine = new PlayerEngine(this);
    connect(m_engine,&PlayerEngine::stateChanged,this,[=](PlayerEngine::PlayerState state){
        if(state == PlayerEngine::PlayerState::PlayingState){
            setPlaying(true);
        }else if(state == PlayerEngine::PlayerState::PausedState){
            setPlaying(false);
        }
    });
    connect(m_engine,&PlayerEngine::showInformation,this,&PlayerController::showInformation);
    connect(m_engine,&PlayerEngine::durationChanged,this,&PlayerController::durationChanged);
    connect(m_engine,&PlayerEngine::positionChanged,this,&PlayerController::positionChanged);
}

PlayerController::~PlayerController()
{

}

PlayerEngine *PlayerController::engine() const
{
    return m_engine;
}

qint64 PlayerController::position() const
{
    return m_engine->position();
}

qint64 PlayerController::duration() const
{
    return m_engine->duration();
}

bool PlayerController::playing() const
{
    return m_playing;
}
Q_INVOKABLE void PlayerController::open(const QUrl &url) {
    m_engine->open(url);
}
Q_INVOKABLE void PlayerController::play() {

    m_engine->play();

    emit playingChanged();
}

void PlayerController::pause()
{
    m_engine->pause();
    m_playing = false;
    emit playingChanged();
}

void PlayerController::stop()
{

}

void PlayerController::skipBack(qint64 position)
{
    m_engine->seek(position-10);
}

void PlayerController::skipForward(qint64 position)
{
    m_engine->seek(position+10);
}

void PlayerController::setSpeed(double speed)
{
    m_engine->setSpeed(speed);
}



void PlayerController::setEngine(PlayerEngine *engine)
{
    m_engine = engine;
}

void PlayerController::setPosition(qint64 position)
{
    m_engine->seek(position);
}

void PlayerController::setPlaying(bool playing)
{
    m_playing = playing;
    emit playingChanged();
}



