#include <archimedes/Ecs.h>
#include <archimedes/Logger.h>
#include <archimedes/audio/AudioException.h>
#include <archimedes/audio/AudioManager.h>

namespace arch::audio {

AudioManager::AudioManager(SoundBank* soundBank): _soundBank(soundBank) {
	for (i32 i = 0; i < 16; i++) {
		_sources[i].initialize(soundBank);
	}
	_chosenSourcesScene = createRef<ecs::ComponentPool<i32>>();
	_chosenSourcesPersistent = createRef<ecs::ComponentPool<i32>>();
	log::info("Audio system: opened audio manager");
}

AudioManager::~AudioManager() {
	log::info("Audio system: closed audio manager");
}

i32 AudioManager::_findEmptyPlayer() const {
	for (i32 i = 0; i < 16; i++) {
		if (_sources[i].getState() == SourceState::clean) {
			return i;
		}
	}
	return -1;
}

Ref<ecs::Domain> AudioManager::_chooseDomain(bool isPersistent){
	return isPersistent ? ecs::GlobalDomain::get() : _currentSceneDomain;
}

Ref<ecs::ComponentPool<i32>> AudioManager::_chooseCpool(bool isPersistent){
	return isPersistent ? _chosenSourcesPersistent : _chosenSourcesScene;
}

void AudioManager::_updateForDomain(bool isPersistent){
	Ref<ecs::Domain> domain = _chooseDomain(isPersistent);
	Ref<ecs::ComponentPool<i32>> chosenSources = _chooseCpool(isPersistent);

	auto sourcesView = domain->view<AudioSourceComponent>();
	for (auto [entity, audioSource] : sourcesView.entityComps()) {
		if(chosenSources->contains(entity)){
			_updateSource(domain, chosenSources, entity, audioSource);
		}
	}
	std::vector<ecs::Entity> entitiesToRemove;
	for (auto entity : chosenSources->entities()){
		if(!sourcesView.contains(entity)){
			entitiesToRemove.push_back(entity);
		}
	}
	for(auto entity : entitiesToRemove){
		i32& sourceIndex = chosenSources->get(entity);
		_sources[sourceIndex].stop();
		chosenSources->removeComponent(entity);
	}
}


void AudioManager::update(Ref<ecs::Domain> sceneDomain) {
	if(_currentSceneDomain != sceneDomain){
		std::vector<ecs::Entity> entitiesToRemove;
		for (auto [entity, sourceIndex] : _chosenSourcesScene->entitiesComps()){
			_sources[sourceIndex].stop();
			entitiesToRemove.push_back(entity);
		}
		for(auto entity : entitiesToRemove){
			_chosenSourcesScene->removeComponent(entity);
		}
		_currentSceneDomain = sceneDomain;
	}
	_updateForDomain(true);
	_updateForDomain(false);
}

void AudioManager::_updateSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<i32>> chosenSources, ecs::Entity entity){
	auto audioSourceOpt = domain->tryGetComponent<AudioSourceComponent>(entity);
	if(!audioSourceOpt.hasValue()){
		return;
	}
	_updateSource(domain, chosenSources, entity, audioSourceOpt.get());

}

void AudioManager::_updateSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<i32>> chosenSources, ecs::Entity entity, AudioSourceComponent& audioSource){
	i32 index = chosenSources->get(entity);

	auto transformOpt = domain->tryGetComponent<scene::components::TransformComponent>(entity);
	if(!transformOpt.hasValue()){
		_sources[index].update(audioSource);
		return;
	}
	auto rigidBodyOpt = domain->tryGetComponent<physics::RigidBodyComponent>(entity);
	if(!rigidBodyOpt.hasValue()){
		_sources[index].update(audioSource, transformOpt.get());
		return;
	}
	_sources[index].update(audioSource, transformOpt.get(), rigidBodyOpt.get());
}

i32 AudioManager::_assignSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<i32>> chosenSources, ecs::Entity entity) {
	i32 index = _findEmptyPlayer();
	if (index == -1) {
		throw AudioException("Audio manager can't find empty source slot");
	}

	chosenSources->addComponent(entity, index);	
	_updateSource(domain, chosenSources, entity);
	log::info("Audio system: audio manager assigned Source with index {}", index);
	return index;
}

void AudioManager::play(ecs::Entity entity, bool isPersistent){
	Ref<ecs::Domain> domain = _chooseDomain(isPersistent);
	Ref<ecs::ComponentPool<i32>> chosenSources = _chooseCpool(isPersistent);

	OptRef<i32> sourceOpt = chosenSources->tryGet(entity);
	i32 index;
	if(!sourceOpt.hasValue()){
		index = _assignSource(domain, chosenSources, entity);
	}
	else{
		index = sourceOpt.get();
	}
	_sources[index].play();
}

void AudioManager::pause(ecs::Entity entity, bool isPersistent){
	Ref<ecs::ComponentPool<i32>> chosenSources = _chooseCpool(isPersistent);

	OptRef<i32> sourceOpt = chosenSources->tryGet(entity);
	if(!sourceOpt.hasValue()){
		return;
	}
	i32 index = sourceOpt.get();
	_sources[index].pause();
}

void AudioManager::stop(ecs::Entity entity, bool isPersistent){
	Ref<ecs::ComponentPool<i32>> chosenSources = _chooseCpool(isPersistent);

	OptRef<i32> sourceOpt = chosenSources->tryGet(entity);
	if(!sourceOpt.hasValue()){
		return;
	}
	i32 index = sourceOpt.get();
	_sources[index].stop();
	_sources[index].clear();
	chosenSources->removeComponent(entity);
}

SourceState AudioManager::getState(ecs::Entity entity, bool isPersistent){
	Ref<ecs::ComponentPool<i32>> chosenSources = _chooseCpool(isPersistent);

	OptRef<i32> sourceOpt = chosenSources->tryGet(entity);
	if(!sourceOpt.hasValue()){
		return;
	}
	i32 index = sourceOpt.get();
	return _sources[index].getState();
}


void AudioManager::updateListener(const ListenerComponent& listener) {
	_listener.update(listener);
}

void AudioManager::updateListener(
	const ListenerComponent& listener,
	const scene::components::TransformComponent& transform,
	const physics::RigidBodyComponent& moveable
) {
	_listener.update(listener, transform, moveable);
}

void AudioManager::setListener(ecs::Domain& domain, ListenerComponent& listener) {
	auto view = domain.view<ListenerComponent>();
	for (auto [entity, listener] : view.entityComps()) {
		listener._isActive = false;
	}
	listener._isActive = true;
	updateListener(listener);
}

void AudioManager::setListener(
	ecs::Domain& domain,
	ListenerComponent& listener,
	const scene::components::TransformComponent& transform,
	const physics::RigidBodyComponent& moveable
) {
	auto view = domain.view<ListenerComponent>();
	for (auto [entity, listener] : view.entityComps()) {
		listener._isActive = false;
	}
	listener._isActive = true;
	updateListener(listener, transform, moveable);
}

} // namespace arch::audio

