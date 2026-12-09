#include <Camera.h>
#include <Constants.h>
#include <RenderEngine.h>
#include <RenderObject.h>
#include <RHICore.h>
#include <RHIHelper.h>
#include <Material.h>
#include <RHIMesh.h>
#include <RHITexture.h>
#include <RHITechnique.h>
#include <RHIBuffer.h>
#include <RHIPipelineStateObject.h>

#include <GUIContext.h>
#include <algorithm>

namespace GameEngine::Render
{
	// Supposed to be as a part of Render Pass
	struct ObjectConstants
	{
		Math::Matrix4x4f World = Math::Matrix4x4f::Identity();
	};

	struct CameraConstants
	{
		Math::Matrix4x4f ViewProjection = Math::Matrix4x4f::Identity();
	};

	struct MaterialConstants
	{
		Math::Vector4f Color = Math::Vector4f::Zero();
	};

	struct Vertex
	{
		Math::Vector3f Pos;
	};

	HAL::RHIBuffer::Ptr m_ObjectCB[RenderCore::g_FrameBufferCount];
	HAL::RHIBuffer::Ptr m_MaterialCB[RenderCore::g_FrameBufferCount];
	HAL::RHIBuffer::Ptr m_CameraCB[RenderCore::g_FrameBufferCount];
	HAL::RHITechnique::Ptr m_Technique;
	HAL::RHIPipelineStateObject::Ptr m_PSO;
	HAL::RHITexture::Ptr depthStencil;
	std::vector<HAL::RHIMesh::Ptr> m_Meshes;
	std::vector<Material*> m_Materials;
	// End: Supposed to be as a part of Render Pass

	RenderEngine::RenderEngine()
	{
		m_rhi = HAL::RHIHelper::CreateRHI("D3D12");

		OnResize();

		GUI::GUIContext::GetInstance()->InitRenderBackend(m_rhi);

		for (int i = 0; i < RenderCore::g_FrameBufferCount; ++i)
		{
			m_CameraCB[i] = m_rhi->CreateBuffer(
				{
					.Count = static_cast<uint32_t>(Core::CameraView::Count),
					.ElementSize = sizeof(CameraConstants),
					.UsageFlag = HAL::RHIBuffer::UsageFlag::ConstantBuffer
				}
			);

			m_ObjectCB[i] = m_rhi->CreateBuffer(
				{
					.Count = RenderCore::g_MaximumRenderObjectCount,
					.ElementSize = sizeof(ObjectConstants),
					.UsageFlag = HAL::RHIBuffer::UsageFlag::ConstantBuffer
				}
			);

			m_MaterialCB[i] = m_rhi->CreateBuffer(
				{
					.Count = RenderCore::g_MaximumRenderObjectCount,
					.ElementSize = sizeof(MaterialConstants),
					.UsageFlag = HAL::RHIBuffer::UsageFlag::ConstantBuffer
				}
			);
		}

		HAL::RHITechnique::ShaderInfo shaderInfo =
		{
			{
				.Type = HAL::RHITechnique::ShaderInfoDescription::ShaderType::VertexShader,
				.ShaderFile = "Object.hlsl",
				.EntryPoint = "VS",
			},
			{
				.Type = HAL::RHITechnique::ShaderInfoDescription::ShaderType::PixelShader,
				.ShaderFile = "Object.hlsl",
				.EntryPoint = "PS",
			}
		};

		HAL::RHITechnique::InputLayout inputLayout =
		{
			{
				.SemanticName = "POSITION",
				.Index = 0,
				.Format = HAL::ResourceFormat::RGB32_FLOAT,
				.InputSlot = 0,
				.InputSlotClass = HAL::RHITechnique::InputLayoutDescription::Classification::PerVertex,
				.InstanceDataStepRate = 0
			}
		};

		HAL::RHITechnique::RootSignature rootSignature =
		{
			{
				.SlotIndex = 0,
				.SpaceIndex = 0,
				.IsConstantBuffer = true
			},
			{
				.SlotIndex = 1,
				.SpaceIndex = 0,
				.IsConstantBuffer = true
			},
			{
				.SlotIndex = 2,
				.SpaceIndex = 0,
				.IsConstantBuffer = true
			}
		};

		m_Technique = m_rhi->CreateTechnique(shaderInfo, inputLayout, rootSignature);

		HAL::RHIPipelineStateObject::Description desc;
		desc.Technique = m_Technique;
		desc.NumRenderTargets = 1;
		desc.RTVFormats[0] = m_rhi->GetSwapChain()->GetCurrentBackBuffer()->GetFormat();
		desc.DSVFormat = depthStencil->GetFormat();

		m_PSO = m_rhi->CreatePSO(desc);

		m_rhi->GetCommandList()->Close();
		m_rhi->GetCommandQueue()->ExecuteCommandLists({ m_rhi->GetCommandList() });

		m_rhi->GetFence()->Sync(m_rhi->GetCommandQueue());
	}

	RenderEngine::~RenderEngine()
	{
		m_rhi->GetFence()->Sync(m_rhi->GetCommandQueue());
		GUI::GUIContext::GetInstance()->Shutdown();
		m_Meshes.clear();
		for (Material* material : m_Materials)
		{
			delete material;
		}
		m_Materials.clear();
		for (size_t frame = 0; frame < RenderCore::g_FrameBufferCount; ++frame)
		{
			m_ObjectCB[frame].Reset();
			m_MaterialCB[frame].Reset();
			m_CameraCB[frame].Reset();
		}
		m_PSO.Reset();
		m_Technique.Reset();
		depthStencil.Reset();
	}

	void RenderEngine::Update(size_t frame, const Core::CameraSnapshots& cameras)
	{
		m_rhi->GetCommandList()->GetAllocator()->Reset();

		m_rhi->GetCommandList()->Reset();

		m_rhi->SetDescriptorHeaps();

		OnResize();

		m_rhi->GetCommandList()->SetPipelineStateObject(m_PSO);

		m_rhi->GetCommandList()->ClearRenderTarget(m_rhi->GetSwapChain()->GetCurrentBackBuffer(), RenderCore::Colors::LightSteelBlue);
		m_rhi->GetCommandList()->ClearDepthStencilView(depthStencil, HAL::ClearFlags::Depth | HAL::ClearFlags::Stencil, 1.0f, 0);

		m_rhi->GetCommandList()->SetRenderTargets(1, m_rhi->GetSwapChain()->GetCurrentBackBuffer(), depthStencil);

		m_rhi->GetCommandList()->SetTechnique(m_Technique);

		auto backBuffer = m_rhi->GetSwapChain()->GetCurrentBackBuffer();
		uint32_t width = backBuffer->GetWidth();
		uint32_t height = backBuffer->GetHeight();
		if (width == 0 || height == 0)
		{
			return;
		}

		constexpr uint32_t mainView = static_cast<uint32_t>(Core::CameraView::Main);
		constexpr uint32_t mapView = static_cast<uint32_t>(Core::CameraView::Minimap);
		if (cameras[mainView])
		{
			DrawView(frame, mainView, *cameras[mainView], HAL::Rect(0, width, 0, height));
		}
		if (cameras[mapView])
		{
			uint32_t shortestSide = std::min(width, height);
			uint32_t margin = std::min(16u, shortestSide / 8);
			uint32_t size = std::min(256u, std::max(1u, shortestSide / 3));
			HAL::Rect mapRect(width - margin - size, width - margin, margin, margin + size);
			DrawView(frame, mapView, *cameras[mapView], mapRect);
		}
	}

	void RenderEngine::DrawView(size_t frame, uint32_t viewIndex, const Core::CameraSnapshot& camera, const HAL::Rect& rect)
	{
		HAL::Viewport viewport(
			static_cast<float>(rect.LeftX), static_cast<float>(rect.RightX),
			static_cast<float>(rect.TopY), static_cast<float>(rect.BottomY), 0.0f, 1.0f);
		m_rhi->GetCommandList()->SetViewport(viewport);
		m_rhi->GetCommandList()->SetScissorRect(rect);
		if (viewIndex == static_cast<uint32_t>(Core::CameraView::Minimap))
		{
			RenderCore::Color mapColor(0.18f, 0.22f, 0.26f, 1.0f);
			m_rhi->GetCommandList()->ClearRenderTarget(m_rhi->GetSwapChain()->GetCurrentBackBuffer(), mapColor, &rect);
			m_rhi->GetCommandList()->ClearDepthStencilView(depthStencil, HAL::ClearFlags::Depth | HAL::ClearFlags::Stencil, 1.0f, 0, &rect);
		}

		float aspectRatio = viewport.GetWidth() / viewport.GetHeight();
		const Core::CameraProjection& parameters = camera.Projection;
		Math::Matrix4x4f projection = parameters.Type == Core::ProjectionType::Perspective
			? Math::ProjectionMatrixLH(parameters.FovY, aspectRatio, parameters.NearZ, parameters.FarZ)
			: Math::OrthographicMatrixLH(parameters.OrthographicHeight * aspectRatio, parameters.OrthographicHeight, parameters.NearZ, parameters.FarZ);
		CameraConstants constants;
		constants.ViewProjection = (camera.View * projection).Transpose();
		auto cameraBuffer = m_CameraCB[m_rhi->GetSwapChain()->GetCurrentBackBufferIdx()];
		// Each view keeps its own 256-byte-aligned element until the GPU finishes.
		cameraBuffer->CopyData(viewIndex, &constants, sizeof(constants));
		m_rhi->GetCommandList()->SetGraphicsConstantBuffer(2, cameraBuffer, viewIndex);
		DrawObjects(frame);
	}

	void RenderEngine::DrawObjects(size_t frame)
	{
		for (RenderObject* renderObject : m_RenderObjects)
		{
			assert(renderObject);

			//Draw
			HAL::RHIMesh::ID meshID = renderObject->GetMeshID();
			Material::ID materialID = renderObject->GetMaterialID();

			assert(meshID >= 0);
			assert(meshID < m_Meshes.size());
			assert(meshID != RenderObject::k_invalidMeshID);
			assert(materialID >= 0);
			assert(materialID < m_Materials.size());
			assert(materialID != RenderObject::k_invalidMaterialID);

			Math::Vector3f position = renderObject->GetPosition(frame);
			Math::Matrix4x4f world = Math::Matrix4x4f::Identity();
			world.SetElement(position.x, 3, 0);
			world.SetElement(position.y, 3, 1);
			world.SetElement(position.z, 3, 2);

			ObjectConstants objConstants;
			objConstants.World = world.Transpose();
			m_ObjectCB[m_rhi->GetSwapChain()->GetCurrentBackBufferIdx()]->CopyData(meshID, &objConstants, sizeof(ObjectConstants));

			Material* material = m_Materials[materialID];
			MaterialConstants matConstants;
			matConstants.Color = material->GetAlbedo();
			m_MaterialCB[m_rhi->GetSwapChain()->GetCurrentBackBufferIdx()]->CopyData(materialID, &matConstants, sizeof(MaterialConstants));

			m_rhi->GetCommandList()->SetMesh(m_Meshes[meshID]);
			m_rhi->GetCommandList()->SetPrimitiveTopology(HAL::PrimitiveTopology::TriangleList);

			m_rhi->GetCommandList()->SetGraphicsConstantBuffer(0, m_ObjectCB[m_rhi->GetSwapChain()->GetCurrentBackBufferIdx()], meshID);
			m_rhi->GetCommandList()->SetGraphicsConstantBuffer(1, m_MaterialCB[m_rhi->GetSwapChain()->GetCurrentBackBufferIdx()], materialID);

			m_rhi->GetCommandList()->DrawIndexedInstanced(
				m_Meshes[meshID]->GetIndexBuffer()->GetDesc().Count,
				1, 0, 0, 0);
		}
	}

	void RenderEngine::OnEndFrame()
	{
		GUI::GUIContext::GetInstance()->Render();

		m_rhi->GetSwapChain()->MakeBackBufferPresentable(m_rhi->GetCommandList());

		m_rhi->GetCommandList()->Close();
		m_rhi->GetCommandQueue()->ExecuteCommandLists({ m_rhi->GetCommandList() });

		m_rhi->GetSwapChain()->Present();

		m_rhi->GetFence()->Sync(m_rhi->GetCommandQueue());
	}

	void RenderEngine::OnResize()
	{
		uint32_t width = Core::g_MainWindowsApplication->GetWidth();
		uint32_t height = Core::g_MainWindowsApplication->GetHeight();
		if (width == 0 || height == 0)
		{
			if (depthStencil)
			{
				return;
			}
			width = std::max(width, 1u);
			height = std::max(height, 1u);
		}
		if (!depthStencil || m_rhi->GetSwapChain()->GetCurrentBackBuffer()->GetWidth() != width ||
			m_rhi->GetSwapChain()->GetCurrentBackBuffer()->GetHeight() != height) [[unlikely]]
		{
			assert(m_rhi->GetCommandList()->GetAllocator());

			m_rhi->GetFence()->Sync(m_rhi->GetCommandQueue());

			m_rhi->GetSwapChain()->Resize(
				m_rhi->GetDevice(),
				width,
				height
			);

			depthStencil.Reset();

			HAL::RHITexture::Description description;
			description.Dimension = HAL::RHITexture::Dimensions::Two;
			description.Width = width;
			description.Height = height;
			description.Format = HAL::ResourceFormat::D24S8;
			description.Flags = HAL::RHITexture::UsageFlags::DepthStencil;

			depthStencil = m_rhi->CreateTexture(description);

			m_rhi->GetFence()->Sync(m_rhi->GetCommandQueue());
		}
	}

	void RenderEngine::CreateRenderObject(RenderCore::Geometry* geometry, RenderObject* renderObject)
	{
		assert(geometry);
		assert(renderObject);

		HAL::RHIMesh::ID meshID = m_Meshes.size();
		HAL::RHIMesh* mesh = m_rhi->CreateMesh(
			{
				.Count = geometry->GetVertexCount(),
				.ElementSize = sizeof(RenderCore::Geometry::VertexType),
				.initData = geometry->GetVertices()
			},
			{
				.Count = geometry->GetIndexCount(),
				.Format = HAL::ResourceFormat::R16_UINT,
				.initData = geometry->GetIndices()
			});

		m_Meshes.push_back(mesh);

		Material::ID materialID = m_Materials.size();
		Material* material = new Material(materialID);
		m_Materials.push_back(material);

		renderObject->SetMeshID(meshID);
		renderObject->SetMaterialID(materialID);
		m_RenderObjects.push_back(renderObject);
	}
}
