#include "ShadowRenderer.h"

#include "RendererDebugging.h"

namespace Luna
{
	std::shared_ptr<IFramebuffer> ShadowRenderer::s_LightFramebuffer = nullptr;

	ShadowRenderer::ShadowRenderer()
	{
	}
	ShadowRenderer::~ShadowRenderer()
	{

	}

	void ShadowRenderer::InitFramebuffer()
	{
		FramebufferSpecification framebufferSpec;
		framebufferSpec.m_Width = 2048; framebufferSpec.m_Height = 2048;
		framebufferSpec.m_ColorAttachments = { RGBA16F };
		framebufferSpec.m_DepthAttachment = DEPTH24STENCIL8;
		framebufferSpec.m_Name = "Shadow Framebuffer";

		s_LightFramebuffer = IFramebuffer::Create(framebufferSpec);
	}

	void ShadowRenderer::ClearFramebuffer()
	{
		float backgroundColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
		s_LightFramebuffer->Clear(backgroundColor);
	}

	void ShadowRenderer::ShadowPass(std::shared_ptr<IRendererAPI> rendererAPI, SceneManager* sceneManager, ObjectTransformPairing<Camera>* camera)
	{
#if defined(_DEBUG)
		std::shared_ptr<IScopedGpuEvent> state = IScopedGpuEvent::Create(rendererAPI->GetDevice(), L"Shadow Pass");
#endif
		s_LightFramebuffer->Bind();

		rendererAPI->StartShadowPass(sceneManager, camera);
		Scene* scene = sceneManager->GetCurrentScene();
		EntityComponentSystem* ECS = scene->GetECS();

		sceneManager->GetAssetManager()->GetShader("Assets/Shaders/NewDepthShader/DepthShader.hlsl")->Bind();
		std::unordered_map<unsigned int, MeshComponent>& meshComponents = ECS->GetAllComponentsOfType<MeshComponent>();
		std::unordered_map<unsigned int, Transform>& transforms = ECS->GetAllComponentsOfType<Transform>();
		for (auto& [id, meshComponent] : meshComponents)
		{
			auto transformIt = transforms.find(meshComponent.gameObject);
			if (transformIt != transforms.end())
			{
				if(meshComponent.mesh->m_HandleState == AssetHandleState::Loaded)
				{
#if defined(_DEBUG)
					// Convert std::string (UTF-8/ANSI) to std::wstring (UTF-16) for Create()
					std::wstring meshPathW(meshComponent.mesh->m_MeshReference->m_Path.begin(), meshComponent.mesh->m_MeshReference->m_Path.end());
					std::shared_ptr<IScopedGpuEvent> meshRenderState = IScopedGpuEvent::Create(rendererAPI->GetDevice(), meshPathW.c_str());
#endif
					meshComponent.mesh->m_MeshReference->BindMesh();

					rendererAPI->RenderIndexed(meshComponent.mesh->m_MeshReference->GetIndexCount(), &transformIt->second, nullptr);
				}
			}
		}

		sceneManager->GetAssetManager()->GetShader("Assets/Shaders/NewDepthShader/DepthShader.hlsl")->Unbind();
		s_LightFramebuffer->Unbind();
	}
}