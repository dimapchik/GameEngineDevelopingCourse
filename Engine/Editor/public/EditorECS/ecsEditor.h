#pragma once

#include <flecs.h>

namespace GameEngine::EntitySystem::EditorECS
{
	struct Position
	{
		float x;
		float y;
		float z;
	};

	struct Speed
	{
		float value;
	};

	struct CameraControl
	{
		bool KeyboardEnabled = false;
	};

	void RegisterEditorEcsControlSystems(flecs::world& world);
}
