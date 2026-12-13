#include <CameraManager.h>
#include <algorithm>
#include <stdexcept>

namespace GameEngine::Core
{
	CameraId CameraManager::CreateCamera(const Camera& camera)
	{
		if (m_NextCameraId == InvalidCameraId)
		{
			throw std::overflow_error("Camera IDs exhausted");
		}
		CameraId cameraId = m_NextCameraId++;
		m_Cameras.emplace(cameraId, camera);
		return cameraId;
	}

	bool CameraManager::RemoveCamera(CameraId cameraId)
	{
		if (m_Cameras.erase(cameraId) == 0)
		{
			return false;
		}
		for (CameraId& assignment : m_Assignments)
		{
			if (assignment == cameraId)
			{
				assignment = InvalidCameraId;
			}
		}
		return true;
	}

	Camera* CameraManager::GetCamera(CameraId cameraId)
	{
		auto camera = m_Cameras.find(cameraId);
		return camera == m_Cameras.end() ? nullptr : &camera->second;
	}

	const Camera* CameraManager::GetCamera(CameraId cameraId) const
	{
		auto camera = m_Cameras.find(cameraId);
		return camera == m_Cameras.end() ? nullptr : &camera->second;
	}

	std::vector<CameraId> CameraManager::GetCameraIds() const
	{
		std::vector<CameraId> cameraIds;
		cameraIds.reserve(m_Cameras.size());
		for (const auto& camera : m_Cameras)
		{
			cameraIds.push_back(camera.first);
		}
		std::sort(cameraIds.begin(), cameraIds.end());
		return cameraIds;
	}

	bool CameraManager::AssignCamera(CameraView view, CameraId cameraId)
	{
		size_t viewIndex = static_cast<size_t>(view);
		if (viewIndex >= m_Assignments.size() || !GetCamera(cameraId))
		{
			return false;
		}
		m_Assignments[viewIndex] = cameraId;
		return true;
	}

	CameraId CameraManager::GetAssignedCamera(CameraView view) const
	{
		size_t viewIndex = static_cast<size_t>(view);
		return viewIndex < m_Assignments.size() ? m_Assignments[viewIndex] : InvalidCameraId;
	}

	CameraSnapshots CameraManager::GetSnapshots() const
	{
		CameraSnapshots snapshots{};
		for (size_t viewIndex = 0; viewIndex < m_Assignments.size(); ++viewIndex)
		{
			if (const Camera* camera = GetCamera(m_Assignments[viewIndex]))
			{
				snapshots[viewIndex] = camera->GetSnapshot();
			}
		}
		return snapshots;
	}
}
