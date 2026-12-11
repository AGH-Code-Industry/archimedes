#include <archimedes/audio/Calls.hpp>

#include <archimedes/audio/SourcePlayer.h>

namespace arch::audio {


void SourcePlayer::_loadClip(const std::string& path){
	u32 alBuffer = _soundBank->getClip(path)->getBuffer();
	alCall(alSourcei, _source, AL_BUFFER, alBuffer);
	_clipPath = path;
}

void SourcePlayer::_updateParamsFromComponent(const AudioSourceComponent& source){
	alCall(alSourcef, _source, AL_PITCH, source.pitch);
	alCall(alSourcef, _source, AL_GAIN, source.gain);
	alCall(alSourcei, _source, AL_LOOPING, source.isLooped);
	alCall(alSourcef, _source, AL_MAX_DISTANCE, source.maxDistance);
	alCall(alSourcef, _source, AL_REFERENCE_DISTANCE, source.referenceDistance);
	alCall(alSourcef, _source, AL_ROLLOFF_FACTOR, source.rolloffFactor);
	alCall(alSourcef, _source, AL_CONE_INNER_ANGLE, source.coneInnerAngle);
	alCall(alSourcef, _source, AL_CONE_OUTER_ANGLE, source.coneOuterAngle);
	alCall(alSourcef, _source, AL_CONE_OUTER_GAIN, source.coneOuterGain);
	alCall(alSourcef, _source, AL_MIN_GAIN, source.minGain);
	alCall(alSourcef, _source, AL_MAX_GAIN, source.maxGain);
}

void SourcePlayer::update(const AudioSourceComponent& source) {
	_updateParamsFromComponent(source);
	if(source.path == _clipPath){
		return;
	}
	if(getState() != SourceState::clean){
		stop();
		_loadClip(source.path);
		play();
		return;
	}
	_loadClip(source.path);	
}

void SourcePlayer::update(
	const AudioSourceComponent& source,
	const scene::components::TransformComponent& transform
) {
	update(source);
	alCall(alSource3f, _source, AL_POSITION, transform.position.x, transform.position.y, 0.0f);
	if (source.isDirectional) {
		float3 direction = transform.rotation * float3(0.0f, 1.0f, 0.0f);
		alCall(alSource3f, _source, AL_DIRECTION, direction.x, direction.y, 0.0f);
	}
}

void SourcePlayer::update(
	const AudioSourceComponent& source,
	const scene::components::TransformComponent& transform,
	const physics::RigidBodyComponent& moveable
) {
	update(source, transform);
	alCall(alSource3f, _source, AL_VELOCITY, moveable.linearVelocity.x, moveable.linearVelocity.y, 0.0f);
}

void SourcePlayer::stop() {
	alCall(alSourceStop, _source);

}

void SourcePlayer::clear(){
	AudioSourceComponent defaultSource{};
	_clipPath = defaultSource.path;
	_updateParamsFromComponent(defaultSource);
	alCall(alSourceRewind, _source);
}

void SourcePlayer::pause() {
	alCall(alSourcePause, _source);
}

void SourcePlayer::play(){
	alCall(alSourcePlay, _source);
}

void SourcePlayer::initialize(SoundBank* soundBank) {
	_soundBank = soundBank;
	alCall(alGenSources, 1, &_source);
}

SourcePlayer::~SourcePlayer() {
	alCall(alDeleteSources, 1, &_source);
}

SourceState SourcePlayer::getState() const {
	ALint state{};
	alCall(alGetSourcei, _source, AL_SOURCE_STATE, &state);
	return SourceState(state);
}
} // namespace arch::audio
