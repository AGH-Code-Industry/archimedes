#pragma once

#include <archimedes/Ecs.h>
#include <archimedes/audio/AudioSourceComponent.h>
#include <archimedes/audio/Listener.h>
#include <archimedes/audio/SourcePlayer.h>
#include <archimedes/physics/components/RigidBodyComponent.h>

namespace arch::audio {

/// @brief Stores all SourcePlayers on the scene and synchronizes their work.
/// Allows for automatic removal of sounds that stopped playing.
class AudioManager {

	Ref<ecs::Domain> _currentSceneDomain;

	///@brief All SourcePlayers on the scene.
	std::array<SourcePlayer, 16> _sources;

	Ref<ecs::ComponentPool<i32>> _chosenSourcesScene;

	Ref<ecs::ComponentPool<i32>> _chosenSourcesPersistent;

	///@brief Listener object used for calculating relative distance and velocity.
	/// Also controls loudness of all played sounds.
	Listener _listener;

	///@brief Tells if the Listener was assigned to a ListenerComponent.
	bool _listenerSet = false;

	///@brief Sound bank storing all clips.
	SoundBank* _soundBank;

	///@brief Finds a SourcePlayer that is not currently used by any component.
	///@returns Index of the non-used SourcePlayer if it was found, -1 otherwise.
	i32 _findEmptyPlayer() const;

	i32 _assignSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<i32>> chosenSources, ecs::Entity entity);

	void _updateSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<i32>> chosenSources, ecs::Entity entity, AudioSourceComponent& audioSource);
	void _updateSource(Ref<ecs::Domain> domain, Ref<ecs::ComponentPool<i32>> chosenSources, ecs::Entity entity);

	void _updateForDomain(bool isPersistent);

	Ref<ecs::Domain> _chooseDomain(bool isPersistent);
	Ref<ecs::ComponentPool<i32>> _chooseCpool(bool isPersistent);

public:

	///@brief Constructor. Initializes all SourcePlayers.
	///@param soundBank SoundBank object responsible for loading all sounds from the disk.
	explicit AudioManager(SoundBank* soundBank);

	///@brief Destructor.
	~AudioManager();

	void play(ecs::Entity entity, bool isPersistent=false);

	void pause(ecs::Entity entity, bool isPersistent=false);

	void stop(ecs::Entity entity, bool isPersistent=false);
	SourceState getState(ecs::Entity entity, bool isPersistent=false);


	void update(Ref<ecs::Domain> sceneDomain);

};
} // namespace arch::audio
