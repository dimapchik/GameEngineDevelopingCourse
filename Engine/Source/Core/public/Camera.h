#pragma once

#include <Core/export.h>
#include <Constants.h>
#include <Matrix.h>
#include <Vector.h>

namespace GameEngine
{
	namespace Core
	{
		enum class ProjectionType
		{
			Perspective,
			Orthographic
		};

		struct CameraProjection
		{
			ProjectionType Type = ProjectionType::Perspective;
			float FovY = 0.25f * Math::Constants::PI;
			float OrthographicHeight = 16.0f;
			float NearZ = 1.0f;
			float FarZ = 1000.0f;
		};

		struct CameraSnapshot
		{
			Math::Matrix4x4f View = Math::Matrix4x4f::Identity();
			CameraProjection Projection;
		};

		class CORE_API Camera final
		{
		public:
			Camera() = default;

		public:
			Math::Matrix4x4f GetViewMatrix() const;
			Math::Vector3f GetPosition() const { return m_Position; }
			void SetPosition(Math::Vector3f position) { m_Position = position; }
			Math::Vector3f GetViewDir() const { return m_ViewDir; }
			void SetViewDir(Math::Vector3f viewDir) { m_ViewDir = viewDir.Normalized(); }
			Math::Vector3f GetRightDir() const;
			Math::Vector3f GetUpDir() const { return m_UpDir; }
			void SetUpDir(Math::Vector3f upDir) { m_UpDir = upDir.Normalized(); }
			const CameraProjection& GetProjection() const { return m_Projection; }
			void SetProjection(const CameraProjection& projection) { m_Projection = projection; }
			CameraSnapshot GetSnapshot() const { return { GetViewMatrix(), m_Projection }; }

			void Rotate(float yaw, float pitch);

		private:
			Math::Vector3f m_Position = Math::Vector3f::Zero();
			Math::Vector3f m_ViewDir{ 0.0f, 0.0f, 1.0f };
			Math::Vector3f m_UpDir{ 0.0f, 1.0f, 0.0f };
			CameraProjection m_Projection;
		};
	}
}
