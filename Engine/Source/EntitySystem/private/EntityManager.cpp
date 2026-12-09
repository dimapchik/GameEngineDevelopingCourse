#include <EntityManager.h>
#include <ECS/ecsSystems.h>

namespace GameEngine::EntitySystem
{
	EntityManager::EntityManager(Render::RenderThread* const renderThread, Core::CameraManager& cameraManager)
	{
		m_World.set(ECS::RenderThreadPtr{ renderThread });
		m_World.set(ECS::CameraManagerPtr{ &cameraManager });

		ECS::RegisterEcsCoreSystems(m_World);
	}

	void EntityManager::Update(float dt)
	{
		m_World.progress(dt);
	}
}
