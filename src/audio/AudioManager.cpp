#include <archimedes/Ecs.h>
#include <archimedes/Logger.h>
#include <archimedes/audio/AudioException.h>
#include <archimedes/audio/AudioManager.h>

namespace arch::audio {

AudioManager::AudioManager(SoundBank* soundBank): _soundBank(soundBank) {
	for (int i = 0; i < 16; i++) {
		_sources[i].initialize(soundBank);
	}
	_chosenSourcesScene = createRef<ecs::ComponentPool<int>>();
	_chosenSourcesPersistent = createRef<ecs::ComponentPool<int>>();
	log::info("Audio system: opened audio manager");
}

AudioManager::~AudioManager() {
	log::info("Audio system: closed audio manager");
}

int AudioManager::_findEmptyPlayer() const {
	for (i32 i = 0; i < 16; i++) {
		if (!_sources[i].isUsed()) {
			return i;
		}
	}
	return -1;
}

Ref<ecs::Domain> AudioManager::_chooseDomain(bool isPersistent){
	return isPersistent ? ecs::GlobalDomain::get() : _currentSceneDomain;
}

Ref<ecs::ComponentPool<int>> AudioManager::_chooseCpool(bool isPersistent){
	return isPersistent ? _chosenSourcesPersistent : _chosenSourcesScene;
}

void AudioManager::_updateForDomain(bool isPersistent){
	Ref<ecs::Domain> domain = _chooseDomain(isPersistent);
	Ref<ecs::ComponentPool<int>> chosenSources = _chooseCpool(isPersistent);

	auto sourcesView = domain->view<AudioSourceComponent>();
	for (auto entity : sourcesView) {
		if(chosenSources->contains(entity)){
			_updateSource(domain, chosenSources, entity);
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

void AudioManager::_updateSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<int>> chosenSources, ecs::Entity entity){
	
}

void AudioManager::_assignSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<int>> chosenSources, ecs::Entity entity) {
	if (chosenSources->contains(entity)){
		throw AudioException("Audio manager can't assign already assigned source");
	}

	int index = _findEmptyPlayer();
	if (index == -1) {
		throw AudioException("Audio manager can't find empty source slot");
	}

	chosenSources->addComponent(entity, index);	
	_updateSource(domain, chosenSources, entity);
	log::info("Audio system: audio manager assigned Source with index {}", index);
}

void AudioManager::play(ecs::Entity entity, bool isPersistent){
	Ref<ecs::Domain> domain = _chooseDomain(isPersistent);
	Ref<ecs::ComponentPool<int>> chosenSources = _chooseCpool(isPersistent);
}

void AudioManager::synchronize(ecs::Domain& domain) {
	// synchronize Sources
	auto sourcesView = domain.view<AudioSourceComponent>();
	for (auto [entity, audioSource] : sourcesView.entityComps()) {
		if (audioSource._id == -1) {
			continue;
		}

		auto transform = domain.tryGetComponent<scene::components::TransformComponent>(entity);
		auto moveable = domain.tryGetComponent<physics::RigidBodyComponent>(entity);

		if (_sourceStates[audioSource._id] == removed) {
			_sourceStates[audioSource._id] = unused;
			_dontRemoveFinished[audioSource._id] = false;
			log::info("Audio system: audio manager removed Source with index {}", audioSource._id);
			audioSource._id = -1;
		} else if (transform.hasValue() && moveable.hasValue()) {
			updateSource(audioSource, transform.get(), moveable.get());
		} else {
			updateSource(audioSource);
		}
	}
	for (int source = 0; source < 16; source++) {
		if (_sourceStates[source] == removed) {
			_sourceStates[source] = unused;
			_dontRemoveFinished[source] = false;
			log::info("Audio system: audio manager removed Source with index {}", source);
		}
	}

	// synchronize Listener
	auto listenersView = domain.view<ListenerComponent>();
	bool activeListenerFound = false;
	for (auto [entity, listener] : listenersView.entityComps()) {
		if (listener._isActive) {
			if (activeListenerFound) {
				throw AudioException("Audio system: there are two active Listeners");
			}
			activeListenerFound = true;
			auto transform = domain.tryGetComponent<scene::components::TransformComponent>(entity);
			auto moveable = domain.tryGetComponent<physics::RigidBodyComponent>(entity);
			if (transform.hasValue() && moveable.hasValue()) {
				updateListener(listener, transform.get(), moveable.get());
			} else {
				updateListener(listener);
			}
			if (!_listenerSet) {
				_listenerSet = true;
				log::info("Audio system: audio manager set the listener");
			}
		}
	}
	if (!activeListenerFound && _listenerSet) {
		_listenerSet = false;
		log::info("Audio system: audio manager unset the listener");
	}
}

void AudioManager::updateSource(const AudioSourceComponent& source) {
	if (source._id == -1) {
		throw AudioException("Audio manager can't update not registered source");
	}
	if (_sourceStates[source._id] == stopped || _sourceStates[source._id] == removed) {
		return;
	}
	_dontRemoveFinished[source._id] = source.dontRemoveFinished;
	_sources[source._id].update(source);
}

void AudioManager::updateSource(
	const AudioSourceComponent& source,
	const scene::components::TransformComponent& transform,
	const physics::RigidBodyComponent& moveable
) {
	if (source._id == -1) {
		throw AudioException("Audio manager can't update not registered source");
	}
	if (_sourceStates[source._id] == stopped || _sourceStates[source._id] == removed) {
		return;
	}
	_dontRemoveFinished[source._id] = source.dontRemoveFinished;
	_sources[source._id].update(source, transform, moveable);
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

