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
#include <algorithm>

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

			m_renderThread->OnEndFrame();

			// The most common idea for such a loop is that it returns false when quit is required, or true otherwise
			quit = !PlatformLoop();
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
		const ImGuiIO& io = ImGui::GetIO();
		if (Core::g_MainWindowsApplication->IsFocused() && !io.WantCaptureMouse && io.MouseWheel != 0.0f)
		{
			Core::CameraId cameraId = m_CameraManager.GetAssignedCamera(Core::CameraView::Main);
			if (Core::Camera* camera = m_CameraManager.GetCamera(cameraId))
			{
				Core::CameraProjection projection = camera->GetProjection();
				float fovDegrees = projection.FovY * 180.0f / Math::Constants::PI;
				fovDegrees = std::clamp(fovDegrees - io.MouseWheel * 5.0f, 30.0f, 90.0f);
				projection.FovY = fovDegrees * Math::Constants::PI / 180.0f;
				camera->SetProjection(projection);
			}
		}

		// Mouse capture controls looking around; keyboard input is gated separately by UI focus.
		if (!GUI::GUIContext::GetInstance()->IsUIHovered() && !Core::g_MainWindowsApplication->IsMouseCaptured() && Core::InputHandler::GetInstance()->IsKeyPressed(Core::MouseButton::RMB) && Core::g_MainWindowsApplication->IsFocused())
		{
			Core::g_MainWindowsApplication->CaptureMouse();
			Core::InputHandler::GetInstance()->OnMouseMove(0.0f, 0.0f);
			GUI::GUIContext::GetInstance()->UnFocus();
		}
		else if (!Core::InputHandler::GetInstance()->IsKeyPressed(Core::MouseButton::RMB) && Core::g_MainWindowsApplication->IsMouseCaptured())
		{
			Core::g_MainWindowsApplication->ReleaseMouse();
		}
		m_EntityManager->GetWorld().set(EntitySystem::EditorECS::CameraControl{
			Core::g_MainWindowsApplication->IsMouseCaptured() || !ImGui::GetIO().WantCaptureKeyboard
		});
		m_EntityManager->Update(dt);
		m_renderThread->PublishCameras(m_CameraManager.GetSnapshots());

		// Should be updated last since a lot of logic is binned to the input handler
		Core::InputHandler::GetInstance()->Update(dt);
	}

	void GameEditor::DrawCameraControls()
	{
		ImGui::SetNextWindowPos(ImVec2(10.0f, 300.0f), ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Cameras", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			Core::CameraId cameraId = m_CameraManager.GetAssignedCamera(Core::CameraView::Main);
			if (ImGui::Button("Create camera"))
			{
				const Core::Camera* source = m_CameraManager.GetCamera(cameraId);
				if (!source)
				{
					source = m_CameraManager.GetCamera(m_MainCameraId);
				}
				cameraId = m_CameraManager.CreateCamera(*source);
				m_CameraManager.AssignCamera(Core::CameraView::Main, cameraId);
			}
			std::string selected = cameraId == Core::InvalidCameraId ? "No camera" : "Camera " + std::to_string(cameraId);
			if (ImGui::BeginCombo("Active", selected.c_str()))
			{
				Core::CameraId minimapId = m_CameraManager.GetAssignedCamera(Core::CameraView::Minimap);
				for (Core::CameraId id : m_CameraManager.GetCameraIds())
				{
					if (id == minimapId)
					{
						continue;
					}
					std::string label = "Camera " + std::to_string(id);
					if (ImGui::Selectable(label.c_str(), id == cameraId))
					{
						cameraId = id;
						m_CameraManager.AssignCamera(Core::CameraView::Main, cameraId);
					}
				}
				ImGui::EndCombo();
			}
			ImGui::BeginDisabled(cameraId == m_MainCameraId || cameraId == Core::InvalidCameraId);
			if (ImGui::Button("Delete active camera"))
			{
				m_CameraManager.RemoveCamera(cameraId);
				cameraId = Core::InvalidCameraId;
			}
			ImGui::EndDisabled();
			if (ImGui::Button("Use original camera"))
			{
				cameraId = m_MainCameraId;
				m_CameraManager.AssignCamera(Core::CameraView::Main, cameraId);
			}
			if (Core::Camera* camera = m_CameraManager.GetCamera(cameraId))
			{
				Math::Vector3f position = camera->GetPosition();
				float coordinates[] = { position.x, position.y, position.z };
				if (ImGui::DragFloat3("Position", coordinates, 0.1f))
				{
					camera->SetPosition(Math::Vector3f(coordinates));
				}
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
