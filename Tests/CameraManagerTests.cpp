#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <CameraManager.h>
#include <ECS/ecsSystems.h>
#include <EditorECS/ecsEditor.h>
#include <ecsControl.h>
#include <ecsPhys.h>
#include <Input/Controller.h>
#include <Input/InputHandler.h>
#include <Window/IWindow.h>
#include <iostream>
#include <stdexcept>

using namespace GameEngine;

namespace
{
	void Check(bool condition, const char* message)
	{
		if (!condition)
		{
			throw std::runtime_error(message);
		}
	}

	bool Near(float a, float b)
	{
		return std::abs(a - b) < 0.0001f;
	}

	void CheckMatrix(const Math::Matrix4x4f& a, const Math::Matrix4x4f& b)
	{
		for (uint8_t row = 0; row < 4; ++row)
		{
			for (uint8_t column = 0; column < 4; ++column)
			{
				Check(Near(a.GetElement(row, column), b.GetElement(row, column)), "Matrix mismatch");
			}
		}
	}

	void TestLifecycle()
	{
		Core::CameraManager manager;
		Check(!manager.GetSnapshots()[0] && !manager.GetSnapshots()[1], "Initial views must be empty");
		auto a = manager.CreateCamera();
		auto b = manager.CreateCamera();
		auto c = manager.CreateCamera();
		Check(manager.AssignCamera(Core::CameraView::Main, a), "Assign A");
		Check(manager.AssignCamera(Core::CameraView::Minimap, b), "Assign B");
		Check(manager.AssignCamera(Core::CameraView::Main, c), "Assign C");
		manager.GetCamera(c)->SetPosition(Math::Vector3f(3.0f, 4.0f, 5.0f));
		const Core::CameraManager& readOnly = manager;
		Check(Near(readOnly.GetCamera(c)->GetPosition().x, 3.0f), "Read updated camera");
		Check(!manager.AssignCamera(Core::CameraView::Main, 9999), "Reject unknown ID");
		Check(manager.GetAssignedCamera(Core::CameraView::Main) == c, "Preserve assignment on failure");
		Core::CameraSnapshots slots[2]{};
		slots[0] = manager.GetSnapshots();
		Check(manager.RemoveCamera(c), "Remove active C");
		Check(!manager.GetCamera(c) && !manager.AssignCamera(Core::CameraView::Main, c), "Reject deleted C");
		Check(manager.GetAssignedCamera(Core::CameraView::Main) == Core::InvalidCameraId, "Reset deleted assignment");
		auto d = manager.CreateCamera();
		Check(d > c && manager.GetCamera(b) && !manager.GetCamera(c), "IDs never reused");
		slots[1] = manager.GetSnapshots();
		Check(slots[0][0].has_value() && !slots[1][0] && slots[1][1].has_value(), "Snapshots belong to their slots");
		Check(Near(slots[0][0]->View.GetElement(3, 0), -3.0f), "Published camera survives deletion");
		Check(manager.AssignCamera(Core::CameraView::Main, b), "Assign same camera to both views");
		Check(manager.RemoveCamera(b), "Remove shared camera");
		Check(!manager.GetSnapshots()[0] && !manager.GetSnapshots()[1], "Clear all assignments");
		Check(!manager.RemoveCamera(b), "Repeated removal is harmless");
		Check(!manager.AssignCamera(Core::CameraView::Count, a), "Reject invalid view");
	}

	void TestProjections()
	{
		Core::Camera camera;
		camera.SetPosition(Math::Vector3f(0.0f, 12.0f, -10.0f));
		camera.SetViewDir(Math::Vector3f(0.0f, -6.0f, 12.0f));
		auto snapshot = camera.GetSnapshot();
		auto originalView = Math::ViewMatrixLH(camera.GetPosition(), camera.GetViewDir(), Math::Vector3f(0.0f, 1.0f, 0.0f));
		CheckMatrix(snapshot.View, originalView);
		for (float aspect : { 0.5f, 1.0f, 16.0f / 9.0f })
		{
			auto projection = Math::ProjectionMatrixLH(snapshot.Projection.FovY, aspect, 1.0f, 1000.0f);
			auto wider = Math::ProjectionMatrixLH(Math::Constants::PI / 3.0f, aspect, 1.0f, 1000.0f);
			Check(wider.GetElement(0, 0) < projection.GetElement(0, 0), "60 degree FOV fits more scene");
			Check(wider.GetElement(1, 1) < projection.GetElement(1, 1), "60 degree FOV reduces height");
			auto ortho = Math::OrthographicMatrixLH(16.0f * aspect, 16.0f, 1.0f, 1000.0f);
			Check(Near(ortho.GetElement(2, 2) + ortho.GetElement(3, 2), 0.0f), "Near depth is zero");
			Check(Near(1000.0f * ortho.GetElement(2, 2) + ortho.GetElement(3, 2), 1.0f), "Far depth is one");
			Check(Near(ortho.GetElement(0, 0) * aspect, ortho.GetElement(1, 1)), "Ortho aspect preserves proportions");
		}
		camera.SetPosition(Math::Vector3f(0.0f, 30.0f, 0.0f));
		camera.SetViewDir(Math::Vector3f(0.0f, -1.0f, 0.0f));
		camera.SetUpDir(Math::Vector3f(0.0f, 0.0f, 1.0f));
		auto view = camera.GetViewMatrix();
		Check(Near(camera.GetRightDir().x, 1.0f), "Top-down right points +X");
		Check(Near(view.GetElement(2, 1), 1.0f) && Near(view.GetElement(3, 2), 30.0f), "Top-down basis is valid");
		camera.Rotate(0.1f, 0.1f);
		Check(Near(camera.GetRightDir().GetLength(), 1.0f), "Rotated top-down basis stays normalized");
	}

	void TestCameraCopies()
	{
		Core::CameraManager manager;
		Check(manager.GetCameraIds().empty(), "New manager has no IDs");
		Core::Camera source;
		source.SetPosition(Math::Vector3f(2.0f, 6.0f, -8.0f));
		source.SetViewDir(Math::Vector3f(1.0f, -1.0f, 2.0f));
		Core::CameraProjection projection = source.GetProjection();
		projection.FovY = Math::Constants::PI / 3.0f;
		source.SetProjection(projection);
		auto original = manager.CreateCamera(source);
		auto minimap = manager.CreateCamera();
		manager.AssignCamera(Core::CameraView::Minimap, minimap);
		auto mapSnapshot = manager.GetSnapshots()[1];
		std::vector<Core::CameraId> ids{ original, minimap };
		for (int i = 0; i < 5; ++i)
		{
			auto copy = manager.CreateCamera(*manager.GetCamera(original));
			ids.push_back(copy);
			CheckMatrix(manager.GetCamera(copy)->GetViewMatrix(), source.GetViewMatrix());
			Check(Near(manager.GetCamera(copy)->GetProjection().FovY, projection.FovY), "Copy preserves FOV");
			manager.GetCamera(copy)->SetPosition(Math::Vector3f(static_cast<float>(i), 0.0f, 0.0f));
		}
		Check(manager.GetCameraIds() == ids, "List includes all cameras in creation order");
		for (Core::CameraId id : ids)
		{
			Check(manager.AssignCamera(Core::CameraView::Main, id), "Switch between stored cameras");
			CheckMatrix(manager.GetSnapshots()[0]->View, manager.GetCamera(id)->GetViewMatrix());
			CheckMatrix(manager.GetSnapshots()[1]->View, mapSnapshot->View);
		}
		CheckMatrix(manager.GetCamera(original)->GetViewMatrix(), source.GetViewMatrix());
		manager.RemoveCamera(ids.back());
		ids.pop_back();
		Check(manager.GetCameraIds() == ids, "List excludes deleted camera");
		Check(!manager.GetSnapshots()[0] && manager.GetSnapshots()[1], "Deleting active copy preserves minimap");
	}

	void TestGameController()
	{
		flecs::world world;
		Core::CameraManager manager;
		world.set(EntitySystem::ECS::CameraManagerPtr{ &manager });
		RegisterEcsControlSystems(world);
		Core::Controller controller(Core::FileSystem::Path(CAMERA_SAMPLE_ROOT "/Assets/Configs/Input_default.ini"));
		Core::InputHandler::GetInstance()->OnMouseMove(0.0f, 0.0f);
		auto a = manager.CreateCamera();
		auto b = manager.CreateCamera();
		manager.GetCamera(b)->SetPosition(Math::Vector3f(10.0f, 20.0f, 30.0f));
		manager.AssignCamera(Core::CameraView::Main, a);
		auto entity = world.entity().set(Position{ 0.0f, 0.0f, 0.0f }).set(Speed{ 10.0f })
			.set(ControllerPtr{ &controller }).set(EntitySystem::ECS::CameraBinding{ a });
		manager.AssignCamera(Core::CameraView::Main, b);
		world.progress(0.1f);
		Check(Near(entity.get<Position>()->x, 10.0f) && Near(manager.GetCamera(b)->GetPosition().z, 30.0f), "Game switch synchronizes pose");
		manager.GetCamera(b)->SetPosition(Math::Vector3f(40.0f, 50.0f, 60.0f));
		world.progress(0.1f);
		auto cameraPosition = manager.GetCamera(b)->GetPosition();
		Check(Near(cameraPosition.x, 40.0f) && Near(cameraPosition.y, 50.0f) && Near(cameraPosition.z, 60.0f), "Game preserves position changed through manager");
		const Position* position = entity.get<Position>();
		Check(Near(position->x, 40.0f) && Near(position->y, 50.0f) && Near(position->z, 60.0f), "Game synchronizes updated camera position");
		Core::InputHandler::GetInstance()->KeyPressed(Core::KeyboardButton::W);
		world.progress(0.1f);
		Core::InputHandler::GetInstance()->KeyReleased(Core::KeyboardButton::W);
		Check(Near(manager.GetCamera(b)->GetPosition().z, 61.0f), "Game input moves from updated camera position");
		Check(Near(manager.GetCamera(a)->GetPosition().z, 0.0f), "Other camera stays unchanged");
		manager.RemoveCamera(b);
		world.progress(0.1f);
		Check(entity.get<EntitySystem::ECS::CameraBinding>()->Id == Core::InvalidCameraId, "Game tolerates deleted camera");
		manager.AssignCamera(Core::CameraView::Main, a);
		world.progress(0.1f);
		Check(Near(entity.get<Position>()->x, 0.0f), "Game restores original pose");
	}

	void TestEditorController()
	{
		flecs::world world;
		Core::CameraManager manager;
		world.set(EntitySystem::ECS::CameraManagerPtr{ &manager });
		world.set(EntitySystem::ECS::RenderThreadPtr{ nullptr });
		EntitySystem::EditorECS::RegisterEditorEcsControlSystems(world);
		Core::g_MainWindowsApplication = std::make_unique<Core::Window>();
		auto a = manager.CreateCamera();
		manager.GetCamera(a)->SetPosition(Math::Vector3f(8.0f, 9.0f, 10.0f));
		auto entity = world.entity().set(EntitySystem::EditorECS::Position{ 0.0f, 0.0f, 0.0f })
			.set(EntitySystem::EditorECS::Speed{ 10.0f }).set(EntitySystem::ECS::CameraBinding{});
		manager.AssignCamera(Core::CameraView::Main, a);
		world.progress(0.1f);
		Check(Near(entity.get<EntitySystem::EditorECS::Position>()->x, 8.0f), "Editor synchronizes even without captured input");
		manager.GetCamera(a)->SetPosition(Math::Vector3f(11.0f, 12.0f, 13.0f));
		world.progress(0.1f);
		const auto* position = entity.get<EntitySystem::EditorECS::Position>();
		Check(Near(position->x, 11.0f) && Near(position->y, 12.0f) && Near(position->z, 13.0f), "Editor synchronizes updated camera without captured input");
		Core::g_MainWindowsApplication->Init(GetModuleHandle(nullptr));
		Core::g_MainWindowsApplication->ReleaseMouse();
		world.set(EntitySystem::EditorECS::CameraControl{ true });
		Core::InputHandler::GetInstance()->OnMouseMove(0.0f, 0.0f);
		manager.GetCamera(a)->SetPosition(Math::Vector3f(20.0f, 30.0f, 40.0f));
		world.progress(0.1f);
		auto cameraPosition = manager.GetCamera(a)->GetPosition();
		Check(Near(cameraPosition.x, 20.0f) && Near(cameraPosition.y, 30.0f) && Near(cameraPosition.z, 40.0f), "Editor preserves position changed through manager");
		position = entity.get<EntitySystem::EditorECS::Position>();
		Check(Near(position->x, 20.0f) && Near(position->y, 30.0f) && Near(position->z, 40.0f), "Editor synchronizes updated camera position");
		HWND window = static_cast<HWND>(Core::g_MainWindowsApplication->GetWindowHandle());
		const int keys[] = { 'W', 'S', 'A', 'D' };
		const float expectedX[] = { 20.0f, 20.0f, 19.0f, 20.0f };
		const float expectedZ[] = { 41.0f, 40.0f, 40.0f, 40.0f };
		for (size_t i = 0; i < std::size(keys); ++i)
		{
			SendMessage(window, WM_KEYDOWN, keys[i], 0);
			world.progress(0.1f);
			SendMessage(window, WM_KEYUP, keys[i], 0);
			cameraPosition = manager.GetCamera(a)->GetPosition();
			Check(Near(cameraPosition.x, expectedX[i]) && Near(cameraPosition.z, expectedZ[i]), "Editor WASD moves without RMB through window input");
		}
		world.set(EntitySystem::EditorECS::CameraControl{ false });
		SendMessage(window, WM_KEYDOWN, 'W', 0);
		world.progress(0.1f);
		Check(Near(manager.GetCamera(a)->GetPosition().z, 40.0f), "UI keyboard capture blocks movement");
		world.set(EntitySystem::EditorECS::CameraControl{ true });
		Core::g_MainWindowsApplication->UnFocus();
		world.progress(0.1f);
		Check(Near(manager.GetCamera(a)->GetPosition().z, 40.0f), "Unfocused editor blocks movement");
		SendMessage(window, WM_KEYUP, 'W', 0);
		Core::g_MainWindowsApplication->Focus();
		Core::InputHandler::GetInstance()->OnMouseMove(12.0f, 6.0f);
		world.progress(0.1f);
		Check(Near(manager.GetCamera(a)->GetViewDir().x, 0.0f), "Mouse without RMB does not rotate camera");
		Core::g_MainWindowsApplication->CaptureMouse();
		world.progress(0.1f);
		Check(!Near(manager.GetCamera(a)->GetViewDir().x, 0.0f), "Editor mouse input rotates the camera");
		Core::InputHandler::GetInstance()->OnMouseMove(0.0f, 0.0f);
		Core::g_MainWindowsApplication->ReleaseMouse();
		auto b = manager.CreateCamera(*manager.GetCamera(a));
		manager.AssignCamera(Core::CameraView::Main, b);
		SendMessage(window, WM_KEYDOWN, 'W', 0);
		world.progress(0.1f);
		SendMessage(window, WM_KEYUP, 'W', 0);
		Check(!Near(manager.GetCamera(b)->GetPosition().z, 40.0f), "New active camera responds to WASD");
		Check(Near(manager.GetCamera(a)->GetPosition().z, 40.0f), "Moving copy leaves original unchanged");
		manager.AssignCamera(Core::CameraView::Main, a);
		DestroyWindow(static_cast<HWND>(Core::g_MainWindowsApplication->GetWindowHandle()));
		manager.RemoveCamera(a);
		world.progress(0.1f);
		Check(entity.get<EntitySystem::ECS::CameraBinding>()->Id == Core::InvalidCameraId, "Editor tolerates deleted camera");
	}
}

int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2, "Expected core, game or editor test suite");
		std::string suite = argv[1];
		if (suite == "core")
		{
			TestLifecycle();
			TestProjections();
			TestCameraCopies();
		}
		else if (suite == "game")
		{
			TestGameController();
		}
		else if (suite == "editor")
		{
			TestEditorController();
		}
		else
		{
			throw std::runtime_error("Unknown test suite");
		}
		std::cout << suite << " camera checks passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
