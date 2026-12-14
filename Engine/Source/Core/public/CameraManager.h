#pragma once

#include <Camera.h>
#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace GameEngine::Core
{
	using CameraId = uint64_t;
	inline constexpr CameraId InvalidCameraId = 0;

	enum class CameraView : size_t
	{
		Main,
		Minimap,
		Count
	};

	using CameraSnapshots = std::array<std::optional<CameraSnapshot>, static_cast<size_t>(CameraView::Count)>;

	class CORE_API CameraManager final
	{
	public:
		CameraId CreateCamera(const Camera& camera = Camera());
		bool RemoveCamera(CameraId cameraId);
		Camera* GetCamera(CameraId cameraId);
		const Camera* GetCamera(CameraId cameraId) const;
		std::vector<CameraId> GetCameraIds() const;
		bool AssignCamera(CameraView view, CameraId cameraId);
		CameraId GetAssignedCamera(CameraView view) const;
		CameraSnapshots GetSnapshots() const;

	private:
		CameraId m_NextCameraId = 1;
		std::unordered_map<CameraId, Camera> m_Cameras;
		std::array<CameraId, static_cast<size_t>(CameraView::Count)> m_Assignments{};
	};
}
