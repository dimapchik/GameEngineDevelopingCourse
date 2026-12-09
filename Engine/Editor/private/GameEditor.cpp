#include <GameEditor.h>

#include <Debug/Console.h>
#include <EditorECS/ecsEditor.h>
#include <ECS/ecsSystems.h>
#include <Camera.h>
#include <DefaultGeometry.h>
#include <Window/IWindow.h>
#include <GUIContext.h>
#include <RenderEngine.h>
#include <LevelEditor/LevelEditor.h>

#include <imgui.h>

namespace GameEngine
{
	GameEditor::GameEditor(
		std::function<bool()> PlatformLoopFunc
	) :
		PlatformLoop(PlatformLoopFunc)
	{
		Core::Camera mainCamera;
		mainCamera.SetPosition(Math::Vector3f(0.0f, 12.0f, -10.0f));
		mainCamera.SetViewDir(Math::Vector3f(0.0f, -6.0f, 12.0f));
		m_MainCameraId = m_CameraManager.CreateCamera(mainCamera);
		m_CameraManager.AssignCamera(Core::CameraView::Main, m_MainCameraId);

		Core::Camera mapCamera;
		mapCamera.SetPosition(Math::Vector3f(0.0f, 30.0f, 0.0f));
		mapCamera.SetViewDir(Math::Vector3f(0.0f, -1.0f, 0.0f));
		// +Z keeps the top-down view basis perpendicular to its direction.
		mapCamera.SetUpDir(Math::Vector3f(0.0f, 0.0f, 1.0f));
		Core::CameraProjection mapProjection;
		mapProjection.Type = Core::ProjectionType::Orthographic;
		mapCamera.SetProjection(mapProjection);
		m_CameraManager.AssignCamera(Core::CameraView::Minimap, m_CameraManager.CreateCamera(mapCamera));

		GUI::GUIContext::GetInstance()->PlatformInit();
		m_renderThread = std::make_unique<Render::RenderThread>();

		m_EntityManager = std::make_unique<EntitySystem::EntityManager>(m_renderThread.get(), m_CameraManager);

		// flecs::world should be initialized first before getting the reference to actual world within the compilable unit
		flecs::world world; world = m_EntityManager->GetWorld().get_world();
		// huge refactoring requires or flecs custom fix because this api redundancy is just annoying

		flecs::entity camera = m_EntityManager->GetWorld().entity()
			.set(EntitySystem::EditorECS::Position{ 0.0f, 12.0f, -10.0f })
			.set(EntitySystem::EditorECS::Speed{ 10.f })
			.set(EntitySystem::ECS::CameraBinding{ m_MainCameraId });

		EntitySystem::EditorECS::RegisterEditorEcsControlSystems(m_EntityManager->GetWorld());

		m_UIWindows.reserve(32);

		m_UIWindows.push_back(new Editor::LevelEditor(m_EntityManager->GetWorld()));
	}

	void GameEditor::Run()
	{
		assert(PlatformLoop != nullptr);

		m_renderThread->WaitForRenderEngineToInit();

		ImGui::SetCurrentContext(GUI::GUIContext::GetInstance()->GetImGuiContext());

		Core::g_GUIWindowsCallback = [](Core::PackedVariables& packedVariables) { return GUI::GUIContext::GetInstance()->UpdateInput(packedVariables); };

		bool quit = false;
		while (!quit)
		{
			m_Timer.Tick();
			float dt = m_Timer.GetDeltaTime();

			GUI::GUIContext::GetInstance()->NewFrame();

			Core::g_MainWindowsApplication->Update();

			Update(dt);

			GUI::GUIContext::GetInstance()->Draw();

			m_renderThread->OnEndFrame([&]() { quit = !PlatformLoop() || quit; });

			// The most common idea for such a loop is that it returns false when quit is required, or true otherwise
			quit = !PlatformLoop() || quit;
		}
	}

	void GameEditor::Update(float dt)
	{
		DrawCameraControls();
		for (GUI::UIWindow* guiWindow : m_UIWindows)
		{
			guiWindow->Update(dt);
			guiWindow->Draw();
		}

		m_EntityManager->Update(dt);
		m_renderThread->PublishCameras(m_CameraManager.GetSnapshots());

		// We want the camera to move only when we are clicking RMB outside the interface
		if (!GUI::GUIContext::GetInstance()->IsUIHovered() && !Core::g_MainWindowsApplication->IsMouseCaptured() && Core::InputHandler::GetInstance()->IsKeyPressed(Core::MouseButton::RMB) && Core::g_MainWindowsApplication->IsFocused())
		{
			Core::g_MainWindowsApplication->CaptureMouse();
			GUI::GUIContext::GetInstance()->UnFocus();
		}
		else if (!Core::InputHandler::GetInstance()->IsKeyPressed(Core::MouseButton::RMB) && Core::g_MainWindowsApplication->IsMouseCaptured())
		{
			Core::g_MainWindowsApplication->ReleaseMouse();
		}

		// Should be updated last since a lot of logic is binned to the input handler
		Core::InputHandler::GetInstance()->Update(dt);
	}

	void GameEditor::DrawCameraControls()
	{
		ImGui::SetNextWindowPos(ImVec2(10.0f, 300.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Cameras", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			if (!m_CameraManager.GetCamera(m_TemporaryCameraId))
			{
				if (ImGui::Button("Create third camera"))
				{
					Core::Camera camera;
					camera.SetPosition(Math::Vector3f(12.0f, 8.0f, 0.0f));
					camera.SetViewDir(Math::Vector3f(-12.0f, -8.0f, 0.0f));
					m_TemporaryCameraId = m_CameraManager.CreateCamera(camera);
				}
			}
			else
			{
				if (ImGui::Button("Use third camera"))
				{
					m_CameraManager.AssignCamera(Core::CameraView::Main, m_TemporaryCameraId);
				}
				if (ImGui::Button("Delete third camera"))
				{
					m_CameraManager.RemoveCamera(m_TemporaryCameraId);
					m_TemporaryCameraId = Core::InvalidCameraId;
				}
			}
			if (ImGui::Button("Use original camera"))
			{
				m_CameraManager.AssignCamera(Core::CameraView::Main, m_MainCameraId);
			}
			Core::CameraId cameraId = m_CameraManager.GetAssignedCamera(Core::CameraView::Main);
			if (Core::Camera* camera = m_CameraManager.GetCamera(cameraId))
			{
				Core::CameraProjection projection = camera->GetProjection();
				float fovDegrees = projection.FovY * 180.0f / Math::Constants::PI;
				if (ImGui::SliderFloat("FOV", &fovDegrees, 30.0f, 90.0f, "%.0f"))
				{
					projection.FovY = fovDegrees * Math::Constants::PI / 180.0f;
					camera->SetProjection(projection);
				}
			}
			else
			{
				ImGui::TextUnformatted("Main view has no camera");
			}
		}
		ImGui::End();
	}
}
