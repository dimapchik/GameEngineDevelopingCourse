#include <Camera.h>
#include <ecsControl.h>
#include <Constants.h>
#include <ECS/ecsSystems.h>
#include <ecsPhys.h>
#include <flecs.h>
#include <Input/Controller.h>
#include <Input/InputHandler.h>
#include <Vector.h>

using namespace GameEngine;

void RegisterEcsControlSystems(flecs::world& world)
{
	world.system<Position, EntitySystem::ECS::CameraBinding, const Speed, const ControllerPtr>()
		.each([](flecs::entity e, Position& position, EntitySystem::ECS::CameraBinding& binding, const Speed& speed, const ControllerPtr& controller)
	{
		Core::CameraManager& manager = *e.world().get<EntitySystem::ECS::CameraManagerPtr>()->ptr;
		Core::CameraId cameraId = manager.GetAssignedCamera(Core::CameraView::Main);
		Core::Camera* camera = manager.GetCamera(cameraId);
		if (!camera)
		{
			binding.Id = Core::InvalidCameraId;
			return;
		}
		if (binding.Id != cameraId)
		{
			Math::Vector3f cameraPosition = camera->GetPosition();
			position = { cameraPosition.x, cameraPosition.y, cameraPosition.z };
			binding.Id = cameraId;
		}
		Core::InputHandler::MouseMovevement mouseMovement = Core::InputHandler::GetInstance()->GetMouseMovement();

		mouseMovement.dx *= 0.25 * Math::Constants::PI / 180.f;
		mouseMovement.dy *= 0.25 * Math::Constants::PI / 180.f;

		camera->Rotate(mouseMovement.dx, mouseMovement.dy);

		Math::Vector3f currentMoveDir = Math::Vector3f::Zero();
		if (controller.ptr->IsPressed("GoLeft"))
		{
			currentMoveDir = currentMoveDir - camera->GetRightDir();
		}
		if (controller.ptr->IsPressed("GoRight"))
		{
			currentMoveDir = currentMoveDir + camera->GetRightDir();
		}
		if (controller.ptr->IsPressed("GoBack"))
		{
			currentMoveDir = currentMoveDir - camera->GetViewDir();
		}
		if (controller.ptr->IsPressed("GoForward"))
		{
			currentMoveDir = currentMoveDir + camera->GetViewDir();
		}
		position.x = position.x + currentMoveDir.Normalized().x * speed.value * e.world().delta_time();
		position.y = position.y + currentMoveDir.Normalized().y * speed.value * e.world().delta_time();
		position.z = position.z + currentMoveDir.Normalized().z * speed.value * e.world().delta_time();
		camera->SetPosition(Math::Vector3f(position.x, position.y, position.z));
	});

	world.system<const Position, Velocity, const ControllerPtr, const BouncePlane, const JumpSpeed>()
		.each([&](const Position& pos, Velocity& vel, const ControllerPtr& controller, const BouncePlane& plane, const JumpSpeed& jump)
	{
		constexpr float planeEpsilon = 0.1f;
		if (plane.x * pos.x + plane.y * pos.y + plane.z * pos.z < plane.w + planeEpsilon)
		{
			if (controller.ptr->IsPressed("Jump"))
			{
				vel.y = jump.value;
			}
		}
	});
}

