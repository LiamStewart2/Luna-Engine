#include "RendererDebugging.h"

#include "RendererAPI.h"
#include "Platform/DirectX11/DX11Debug.h"

namespace Luna
{
	std::shared_ptr<IScopedGpuEvent> IScopedGpuEvent::Create(void* device, const wchar_t* name)
	{
		switch (IRendererAPI::GetAPI())
		{
			case(RendererAPIType::DirectX11):	return std::make_shared<DX11ScopedGpuEvent>((ID3D11DeviceContext*)device, name);
			case RendererAPIType::OpenGL:		return nullptr;
		}
		std::cerr << "Unknown RendererAPI!\n"; return nullptr;
	}
}