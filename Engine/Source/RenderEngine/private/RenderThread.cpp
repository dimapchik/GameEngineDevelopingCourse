#include <RenderCommands.h>
#include <RenderEngine.h>
#include <RenderThread.h>

using namespace GameEngine::Render;

namespace
{
	// Function to run render thread
	static void RunThisThread(void* thisPtr)
	{
		RenderThread* const self = reinterpret_cast<RenderThread*>(thisPtr);
		self->Run();
	}
}

namespace GameEngine::Render
{
	RenderThread::RenderThread()
	{
		assert(m_CurMainFrame == 0);

		s_MainThreadId = std::this_thread::get_id();

		m_FreeFrames[m_CurMainFrame].acquire();
		frameMutex[m_CurMainFrame].lock();

		m_Thread = std::make_unique<std::jthread>(RunThisThread, this);
	}

	RenderThread::~RenderThread()
	{
		m_Thread->request_stop();
		frameMutex[m_CurMainFrame].unlock();
		m_FramesReady.release();
		m_Thread->join();
		delete m_RenderEngine;
	}

	// Render Loop
	void RenderThread::Run()
	{
		s_RenderThreadId = std::this_thread::get_id();

		m_RenderEngine = new RenderEngine();

		m_RenderEngineIsReady.release();

		while (true)
		{
			m_FramesReady.acquire();
			if (m_Thread->get_stop_token().stop_requested())
			{
				break;
			}
			{
				std::lock_guard<std::mutex> lock(frameMutex[m_CurrRenderFrame]);

				ProcessCommands();

				m_RenderEngine->Update(m_CurrRenderFrame, m_CameraFrames[m_CurrRenderFrame]);

				m_RenderEngine->OnEndFrame();
			}
			m_FreeFrames[m_CurrRenderFrame].release();

			OnEndFrame();
		}
	}

	bool RenderThread::IsRenderThread()
	{
		return s_RenderThreadId == std::this_thread::get_id();
	}

	template<typename... Args>
	void RenderThread::EnqueueCommand(ERC command, Args... args)
	{
		switch (command)
		{
		case ERC::CreateRenderObject:
			m_commands[m_CurMainFrame].push_back(
				new EnqueuedRenderCommand(
					[this](RenderCore::Geometry* geometry, RenderObject* renderObject) { m_RenderEngine->CreateRenderObject(geometry, renderObject); },
					std::forward<Args>(args)...)
			);
			break;
		default:
			assert(0);
			break;
		}

		if (IsRenderThread())
		{
			RenderCommand* renderCommand = m_commands[m_CurMainFrame].back();
			renderCommand->DoTask();
			delete renderCommand;
			m_commands[m_CurMainFrame].pop_back();
		}
	}

	void RenderThread::ProcessCommands()
	{
		for (auto& command : m_commands[m_CurrRenderFrame])
		{
			command->DoTask();
			delete command;
		}

		m_commands[m_CurrRenderFrame].clear();
	}

	void RenderThread::OnEndFrame(const std::function<void()>& whileWaiting)
	{
		SwitchFrame(whileWaiting);
	}

	void RenderThread::PublishCameras(const Core::CameraSnapshots& cameras)
	{
		assert(std::this_thread::get_id() == s_MainThreadId);
		m_CameraFrames[m_CurMainFrame] = cameras;
	}

	void RenderThread::SwitchFrame(const std::function<void()>& whileWaiting)
	{
		if (IsRenderThread())
		{
			m_CurrRenderFrame = GetNextFrame(m_CurrRenderFrame);
		}
		else
		{
			frameMutex[m_CurMainFrame].unlock();
			m_FramesReady.release();

			m_CurMainFrame = GetNextFrame(m_CurMainFrame);

			// DXGI resize can send window messages while the main thread waits for this slot.
			while (!m_FreeFrames[m_CurMainFrame].try_acquire_for(std::chrono::milliseconds(1)))
			{
				if (whileWaiting)
				{
					whileWaiting();
				}
			}
			frameMutex[m_CurMainFrame].lock();
		}
	}

	size_t RenderThread::GetNextFrame(size_t frameNumber) const
	{
		return (frameNumber + 1) % RenderCore::g_FrameBufferCount;
	}

	RenderEngine* RenderThread::GetRenderEngine()
	{
		return m_RenderEngine;
	}

	void RenderThread::WaitForRenderEngineToInit()
	{
		m_RenderEngineIsReady.acquire();
	}
}
