#pragma once

#include <Geometry.h>
#include <RenderEngine/export.h>
#include <RenderObject.h>
#include <Window/IWindow.h>
#include <CameraManager.h>

namespace GameEngine::Render
{
	namespace HAL
	{
		class RHIContext;
		struct Rect;
	}

	class RENDER_ENGINE_API RenderEngine final
	{
	public:
		RenderEngine();
		~RenderEngine();

		void Update(size_t frame, const Core::CameraSnapshots& cameras);
		void OnResize();
		void OnEndFrame();

		void CreateRenderObject(RenderCore::Geometry* geometry, RenderObject* renderObject);

		std::shared_ptr<HAL::RHIContext> GetRHI() const { return m_rhi; }

	private:
		void DrawView(size_t frame, uint32_t viewIndex, const Core::CameraSnapshot& camera, const HAL::Rect& rect);
		void DrawObjects(size_t frame);
		std::vector<RenderObject*> m_RenderObjects;

		std::shared_ptr<HAL::RHIContext> m_rhi;
	};
}
