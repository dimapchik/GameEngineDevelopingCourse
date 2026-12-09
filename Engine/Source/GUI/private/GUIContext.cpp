#include <GUIContext.h>
#include <GUIPlatform.h>
#include <RHIContext.h>

namespace GameEngine::GUI
{
	GUIContext* GUIContext::m_Instance = nullptr;

	GUIContext* const GUIContext::GetInstance()
	{
		if (m_Instance == nullptr) [[unlikely]]
		{
			m_Instance = new GUIContext();
		}

		return m_Instance;
	}

	void GUIContext::PlatformInit()
	{
		GUIContextPlatform::Init();
	}

	void GUIContext::InitRenderBackend(std::shared_ptr<Render::HAL::RHIContext> rhiContext)
	{
		GUIContextPlatform::InitRenderBackend(rhiContext);
	}

	bool GUIContext::UpdateInput(Core::PackedVariables& arguments)
	{
		return GUIContextPlatform::UpdateInput(arguments);
	}

	void GUIContext::NewFrame()
	{
		GUIContextPlatform::NewFrame();
		ImGui::NewFrame();
	}

	ImGuiContext* GUIContext::GetImGuiContext()
	{
		return ImGui::GetCurrentContext();
	}

	void GUIContext::Render()
	{
		std::lock_guard lock(m_DrawDataMutex);
		if (m_DrawData.size() > 0) [[likely]]
		{
			GUIContextPlatform::Render(m_DrawData.front());

			m_DrawData.front()->CmdLists.clear_delete();
			delete m_DrawData.front();
			m_DrawData.pop();
		}
	}

	bool GUIContext::IsUIHovered() const
	{
		return ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow);
	}

	void GUIContext::UnFocus() const
	{
		ImGui::SetWindowFocus(nullptr);
	}

	void GUIContext::Draw()
	{
		ImGui::Render();
		
		ImDrawData* renderData = new ImDrawData(*ImGui::GetDrawData());

		for (uint32_t i = 0; i < ImGui::GetDrawData()->CmdListsCount; ++i)
		{
			renderData->CmdLists[i] = ImGui::GetDrawData()->CmdLists[i]->CloneOutput();
		}

		std::lock_guard lock(m_DrawDataMutex);
		m_DrawData.push(renderData);
	}

	void GUIContext::Shutdown()
	{
		std::lock_guard lock(m_DrawDataMutex);
		while (!m_DrawData.empty())
		{
			m_DrawData.front()->CmdLists.clear_delete();
			delete m_DrawData.front();
			m_DrawData.pop();
		}
		GUIContextPlatform::Shutdown();
	}
}
