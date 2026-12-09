#pragma once

#include <flecs.h>

namespace GameEngine::Core
{
	class Controller;
}

struct ControllerPtr
{
	GameEngine::Core::Controller* ptr;
};

struct JumpSpeed
{
	float value;
};

void RegisterEcsControlSystems(flecs::world& world);

