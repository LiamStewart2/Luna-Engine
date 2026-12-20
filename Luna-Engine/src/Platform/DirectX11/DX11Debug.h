#pragma once

#include <d3d11_4.h>
#include <wrl/client.h>

#include "Renderer/RendererDebugging.h"

namespace Luna
{
	class DX11ScopedGpuEvent : public IScopedGpuEvent
	{
	public:
		DX11ScopedGpuEvent(ID3D11DeviceContext* device, const wchar_t* name)
		{
			device->QueryInterface(__uuidof(ID3DUserDefinedAnnotation), (void**)&m_Annotation);

			if(m_Annotation) m_Annotation->BeginEvent(name);
		}

		virtual ~DX11ScopedGpuEvent()
		{
			if(m_Annotation) m_Annotation->EndEvent();
		}

		DX11ScopedGpuEvent(const DX11ScopedGpuEvent&) = delete;
		DX11ScopedGpuEvent& operator=(const DX11ScopedGpuEvent&) = delete;
	private:
		ID3DUserDefinedAnnotation* m_Annotation;
	};
}