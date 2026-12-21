#include "Application.h"

#include <iostream>

//#define STB_IMAGE_IMPLEMENTATION
#include "STB/stb_image.h"

#include "Renderer/RendererDebugging.h"

Application::Application()
{
	Init();
	MainLoop();
}

Application::~Application()
{
	Terminate();
}

int Application::Init()
{
	glfwInit();

	window = LunaWindow::NewWindow("Luna Editor", SCREEN_WIDTH, SCREEN_HEIGHT);
	window->SetNewIcon("Assets/Textures/moonicon.png");

	m_RendererContext = Luna::RendererContext::Create((void*)window->GetHandle());

	Luna::ReworkedRenderer::Init(m_RendererContext);
	Luna::AssetLoader::LinkJobManager(&m_JobManager);

	m_ProjectManager.OnEditorStart(&sceneManager);
		
	Luna::FramebufferSpecification framebufferSpec = {
		SCREEN_WIDTH, SCREEN_HEIGHT,
		{Luna::FramebufferTextureFormat::RGBA8},
		Luna::DepthTextureFormat::DEPTH24STENCIL8,
		false,
		"Editor Framebuffer"
	};
	Luna::FramebufferSpecification gameFramebufferSpec = {
		SCREEN_WIDTH, SCREEN_HEIGHT,
		{Luna::FramebufferTextureFormat::RGBA8},
		Luna::DepthTextureFormat::DEPTH24STENCIL8,
		false,
		"Game Framebuffer"
	};
	Luna::FramebufferSpecification backbufferspec = {
		SCREEN_WIDTH, SCREEN_HEIGHT,
		{Luna::FramebufferTextureFormat::RGBA8},
		Luna::DepthTextureFormat::DEPTH24STENCIL8,
		true,
		"Backbuffer Framebuffer"
	};
	m_Framebuffer = Luna::IFramebuffer::Create(framebufferSpec);
	m_GameFramebuffer = Luna::IFramebuffer::Create(gameFramebufferSpec);
	m_Backbuffer = Luna::IFramebuffer::Create(backbufferspec);

	imGuiLayer = ImGuiLayer(window, sceneManager.GetAssetManager(), &sceneManager, &m_ProjectManager, &m_JobManager);

	return 0;
}

void Application::Terminate()
{
	glfwTerminate();
}

void Application::MainLoop()
{
	double lastTime = glfwGetTime();
	int frameCount = 0;

	while (!window->ShouldClose())
	{
		double currentTime = glfwGetTime();
		frameCount++;
		if (currentTime - lastTime >= 1.0)
		{
			std::string title = "FPS: " + std::to_string(frameCount);
			window->SetNewTitle(title.c_str());

			frameCount = 0;
			lastTime = currentTime;
		}
		HandleInput();

		Update();

		Render();

		window->Update();
		m_RendererContext->SwapBuffers();
	}
	sceneManager.UnloadCurrentScene();
	LunaWindow::CloseWindow(window);
}

void Application::HandleInput()
{
	if(window->GetKey(GLFW_KEY_F1) == GLFW_PRESS)
		LunaWindow::CloseWindow(window);
}

void Application::ResizeCallback(GLFWwindow* handle, int width, int height)
{
	m_Backbuffer->Resize(width, height);
}

void Application::Update()
{
	sceneManager.GetCurrentScene()->GetScriptManager()->RecompileUpdatedScripts(sceneManager.GetCurrentScene()->GetECS());

	sceneManager.Update(runtime);
	


	Transform cameraTransform = Transform(0, editorCamera.m_Position, glm::quat(glm::radians(editorCamera.m_Rotation)));
	ObjectTransformPairing<Camera> cameraPair = { (Camera*)&editorCamera, &cameraTransform };
	
	imGuiLayer.Update(cameraPair, m_Framebuffer, runtime, m_GameFramebuffer);
	
	editorCamera.Update();
}

void Application::Render()
{
	Luna::AssetLoader::CreateGPUObjectsFromQueue();


	Transform cameraTransform = Transform(0, editorCamera.m_Position, glm::quat(glm::radians(editorCamera.m_Rotation)));
	ObjectTransformPairing<Camera> cameraPair = { (Camera*)&editorCamera, &cameraTransform };

	{
#if defined(_DEBUG)
		std::shared_ptr<Luna::IScopedGpuEvent> state = Luna::IScopedGpuEvent::Create(
			Luna::ReworkedRenderer::GetRendererAPI()->GetDevice(), 
			L"Editor Pass"
		);
#endif

		m_Framebuffer->Bind();

		float editorBackground[4] = { 0.2f, 0.2f, 0.2f, 1.0f };
		m_Framebuffer->Clear(editorBackground);

		Luna::ReworkedRenderer::BeginFrame(&sceneManager, m_Framebuffer.get(), &cameraPair);

		Luna::ReworkedRenderer::Render(&sceneManager, m_Framebuffer.get());

		Luna::ReworkedRenderer::EndFrame(&sceneManager, m_Framebuffer.get());

		m_Framebuffer->Unbind();
	}
	
	float* background = glm::value_ptr(sceneManager.GetCurrentScene()->GetMainCameraComponent()->m_CameraBackgroundColor);
	{
#if defined(_DEBUG)
		std::shared_ptr<Luna::IScopedGpuEvent> state = Luna::IScopedGpuEvent::Create(
			Luna::ReworkedRenderer::GetRendererAPI()->GetDevice(),
			L"Game Pass"
		);
#endif

		m_GameFramebuffer->Bind();

		m_GameFramebuffer->Clear(background);

		cameraPair = { nullptr, nullptr };
		Luna::ReworkedRenderer::BeginFrame(&sceneManager, m_GameFramebuffer.get(), &cameraPair);

		Luna::ReworkedRenderer::Render(&sceneManager, m_GameFramebuffer.get(), &cameraPair);

		Luna::ReworkedRenderer::EndFrame(&sceneManager, m_GameFramebuffer.get());
	}

	m_Backbuffer->Clear(background); 
	m_Backbuffer->Bind();

	{
#if defined(_DEBUG)
		std::shared_ptr<Luna::IScopedGpuEvent> state = Luna::IScopedGpuEvent::Create(
			Luna::ReworkedRenderer::GetRendererAPI()->GetDevice(),
			L"ImGUI Pass"
		);
#endif
		imGuiLayer.Render();
	}
}
