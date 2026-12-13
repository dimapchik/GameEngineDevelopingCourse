#include <Camera.h>
#include <Constants.h>
#include <EditorECS/ecsEditor.h>
#include <ECS/ecsSystems.h>
#include <flecs.h>
#include <Input/InputHandler.h>
#include <Vector.h>
#include <Geometry.h>
#include <RenderThread.h>
#include <RenderObject.h>
#include <Window/IWindow.h>

namespace GameEngine::EntitySystem::EditorECS
{
	void RegisterEditorEcsControlSystems(flecs::world& world)
	{
		world.set(CameraControl{});
		static const EntitySystem::ECS::RenderThreadPtr* renderThread = world.get<EntitySystem::ECS::RenderThreadPtr>();

		world.system<EntitySystem::ECS::RenderObjectPtr, const Position>()
			.each([&](EntitySystem::ECS::RenderObjectPtr& renderObject, const Position& position)
				{
					if (renderObject.ptr) [[likely]]
					{
						renderObject.ptr->SetPosition(Math::Vector3f(position.x, position.y, position.z), renderThread->ptr->GetMainFrame());
					}
				});

		world.system<Position, ECS::CameraBinding, const Speed>()
			.each([](flecs::entity e, Position& position, ECS::CameraBinding& binding, const Speed& speed)
				{
					Core::CameraManager& manager = *e.world().get<ECS::CameraManagerPtr>()->ptr;
					Core::CameraId cameraId = manager.GetAssignedCamera(Core::CameraView::Main);
					Core::Camera* camera = manager.GetCamera(cameraId);
					if (!camera)
					{
						binding.Id = Core::InvalidCameraId;
						return;
					}
					Math::Vector3f cameraPosition = camera->GetPosition();
					position = { cameraPosition.x, cameraPosition.y, cameraPosition.z };
					binding.Id = cameraId;
					if (!Core::g_MainWindowsApplication->IsFocused()) [[unlikely]]
					{
						return;
					}

					if (Core::g_MainWindowsApplication->IsMouseCaptured())
					{
						Core::InputHandler::MouseMovevement mouseMovement = Core::InputHandler::GetInstance()->GetMouseMovement();

						mouseMovement.dx *= 0.25 * (Math::Constants::PI / 180.f);
						mouseMovement.dy *= 0.25 * (Math::Constants::PI / 180.f);

						camera->Rotate(mouseMovement.dx, mouseMovement.dy);
					}
					if (!e.world().get<CameraControl>()->KeyboardEnabled)
					{
						return;
					}

					Math::Vector3f currentMoveDir = Math::Vector3f::Zero();
					if (Core::InputHandler::GetInstance()->IsKeyPressed(Core::KeyboardButton::A))
					{
						currentMoveDir = currentMoveDir - camera->GetRightDir();
					}
					if (Core::InputHandler::GetInstance()->IsKeyPressed(Core::KeyboardButton::D))
					{
						currentMoveDir = currentMoveDir + camera->GetRightDir();
					}
					if (Core::InputHandler::GetInstance()->IsKeyPressed(Core::KeyboardButton::S))
					{
						currentMoveDir = currentMoveDir - camera->GetViewDir();
					}
					if (Core::InputHandler::GetInstance()->IsKeyPressed(Core::KeyboardButton::W))
					{
						currentMoveDir = currentMoveDir + camera->GetViewDir();
					}
					position.x = position.x + currentMoveDir.Normalized().x * speed.value * e.world().delta_time();
					position.y = position.y + currentMoveDir.Normalized().y * speed.value * e.world().delta_time();
					position.z = position.z + currentMoveDir.Normalized().z * speed.value * e.world().delta_time();
					camera->SetPosition(Math::Vector3f(position.x, position.y, position.z));
				});
	}
};
