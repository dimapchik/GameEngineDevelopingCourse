#pragma once

#include <RenderEngine/export.h>
#include <RenderCommand.h>
#include <RenderCore.h>
#include <Threads.h>
#include <CameraManager.h>

namespace GameEngine::Render
{
	namespace HAL
	{
		class RHIContext;
	}

	class RenderEngine;

	enum class ERC : uint32_t
	{
		CreateRenderObject = 0,
	};

	class RENDER_ENGINE_API RenderThread final
	{
	public:
		using Ptr = std::unique_ptr<RenderThread>;

	public:
		RenderThread();
		~RenderThread();

	public:
		void Run();

		template<typename... Args>
		void EnqueueCommand(ERC command, Args... args);

		void OnEndFrame(const std::function<void()>& whileWaiting = {});
		void PublishCameras(const Core::CameraSnapshots& cameras);

		size_t GetMainFrame() const { return m_CurMainFrame; }

		RenderEngine* GetRenderEngine();

		static bool IsRenderThread();

		void WaitForRenderEngineToInit();

	private:
		void ProcessCommands();
		void SwitchFrame(const std::function<void()>& whileWaiting);
		size_t GetNextFrame(size_t frameNumber) const;

		inline static std::jthread::id s_RenderThreadId;
		inline static std::jthread::id s_MainThreadId;
		std::unique_ptr<std::jthread> m_Thread;
		std::mutex frameMutex[RenderCore::g_FrameBufferCount];
		std::binary_semaphore m_RenderEngineIsReady{ 0 };
		std::counting_semaphore<RenderCore::g_FrameBufferCount + 1> m_FramesReady{ 0 };
		std::binary_semaphore m_FreeFrames[RenderCore::g_FrameBufferCount]{ std::binary_semaphore{ 1 }, std::binary_semaphore{ 1 } };

		RenderEngine* m_RenderEngine = nullptr;

		size_t m_CurrRenderFrame = 0;
		size_t m_CurMainFrame = 0;

		std::vector<RenderCommand*> m_commands[RenderCore::g_FrameBufferCount];
		Core::CameraSnapshots m_CameraFrames[RenderCore::g_FrameBufferCount]{};
	};
}
