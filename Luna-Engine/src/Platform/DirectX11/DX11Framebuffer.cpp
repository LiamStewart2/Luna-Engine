#include "DX11Framebuffer.h"

#include <d3d11_4.h>
#include <Windows.h>

#include "DX11RendererContext.h"
#include "DX11Debug.h"

namespace Luna
{
	//Converts the Luna API Texture Formats into DX11 compatible Format types
	static DXGI_FORMAT ToDXGIFormat(FramebufferTextureFormat format)
	{
		switch (format)
		{
		case FramebufferTextureFormat::RGBA8:   return DXGI_FORMAT_R8G8B8A8_UNORM;
		case FramebufferTextureFormat::RGBA16F: return DXGI_FORMAT_R16G16B16A16_FLOAT;
		default: return DXGI_FORMAT_UNKNOWN;
		}
	}
	static DXGI_FORMAT ToDXGIDepthFormat(DepthTextureFormat format)
	{
		switch (format)
		{
		case DepthTextureFormat::DEPTH24STENCIL8: return DXGI_FORMAT_D24_UNORM_S8_UINT;
		case DepthTextureFormat::DEPTH32F:        return DXGI_FORMAT_D32_FLOAT;
		default: return DXGI_FORMAT_UNKNOWN;
		}
	}

	DX11Framebuffer::DX11Framebuffer(const FramebufferSpecification& spec)
		: m_Spec(spec)
	{
		Invalidate();
	}
	DX11Framebuffer::~DX11Framebuffer()
	{
		Release();
	}

	void DX11Framebuffer::Bind()
	{
		//Invalidate();
		DX11RendererContext::GetContext()->GetImmediateContext()->OMSetRenderTargets((UINT)m_ColorRTVs.size(), m_ColorRTVs.data(), m_DSV);

		// Update viewport to framebuffer size
		D3D11_VIEWPORT vp{};
		vp.Width = (FLOAT)m_Spec.m_Width;
		vp.Height = (FLOAT)m_Spec.m_Height;
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		vp.TopLeftX = 0;
		vp.TopLeftY = 0;
		DX11RendererContext::GetContext()->GetImmediateContext()->RSSetViewports(1, &vp);
	}

	void DX11Framebuffer::Unbind()
	{
		DX11RendererContext::GetContext()->GetImmediateContext()->OMSetRenderTargets(0, nullptr, nullptr);
	}

	void DX11Framebuffer::Resize(const unsigned int& width, const unsigned int& height)
	{
		m_Spec.m_Width = width; m_Spec.m_Height = height;
		Invalidate();
	}

	void DX11Framebuffer::Clear(const float color[4])
	{	
		for(size_t i = 0; i < m_Spec.m_ColorAttachments.size(); i++)
			DX11RendererContext::GetContext()->GetImmediateContext()->ClearRenderTargetView(m_ColorRTVs[i], color);
		if(m_DSV)
			DX11RendererContext::GetContext()->GetImmediateContext()->ClearDepthStencilView(m_DSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	}

	unsigned int DX11Framebuffer::GetWidth() const
	{
		return m_Spec.m_Width;
	}

	unsigned int DX11Framebuffer::GetHeight() const
	{
		return m_Spec.m_Height;
	}
	void* DX11Framebuffer::GetColorAttachment(int index)
	{
		if (index < (int)m_ColorSRVs.size() && index >= 0)
			return m_ColorSRVs[index];
		return nullptr;
	}
	void* DX11Framebuffer::GetDepthAttachment()
	{
		return m_DSRV;
	}

	void DX11Framebuffer::Invalidate()
	{
		Release();
		
		ID3D11Device* device = DX11RendererContext::GetContext()->GetDevice();

		// IF IN THE SWAP CHAIN
		// we can access the backbuffer
		if (m_Spec.m_SwapChainTarget)
		{
			ID3D11Texture2D* backbuffer = nullptr;
			DX11RendererContext::GetContext()->GetSwapChain()->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&backbuffer);

			ID3D11RenderTargetView* rtv = nullptr;
			device->CreateRenderTargetView(backbuffer, nullptr, &rtv);

			ID3D11ShaderResourceView* srv = nullptr;
			device->CreateShaderResourceView(backbuffer, nullptr, &srv);
			backbuffer->Release();

			m_ColorSRVs.push_back(srv);
			m_ColorRTVs.push_back(rtv);

			DXGI_FORMAT depthForamt = ToDXGIDepthFormat(m_Spec.m_DepthAttachment);
			if (depthForamt != DXGI_FORMAT_UNKNOWN)
			{
				D3D11_TEXTURE2D_DESC backbufferDesc = {};
				backbuffer->GetDesc(&backbufferDesc);

				D3D11_TEXTURE2D_DESC depthDesc = {};
				depthDesc.Width = backbufferDesc.Width;
				depthDesc.Height = backbufferDesc.Height;
				depthDesc.MipLevels = 1;
				depthDesc.ArraySize = 1;
				depthDesc.Format = depthForamt;
				depthDesc.SampleDesc.Count = 1;
				depthDesc.Usage = D3D11_USAGE_DEFAULT;
				depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

				ID3D11Texture2D* depthTex = nullptr;
				device->CreateTexture2D(&depthDesc, nullptr, &depthTex);
				device->CreateDepthStencilView(depthTex, nullptr, &m_DSV);

				depthTex->Release();

				DX11Debug::SetObjectDebugName(depthTex, "Depth Texture: " + m_Spec.m_Name);
				DX11Debug::SetObjectDebugName(m_DSV, "Depth Stencil View: " + m_Spec.m_Name);
			}
			return;
		}


		// IF NOT IN THE SWAP CHAIN
		// then we need to make the textures for DX11
		m_ColorRTVs.resize(m_Spec.m_ColorAttachments.size());
		m_ColorSRVs.resize(m_Spec.m_ColorAttachments.size());
		for (size_t i = 0; i < m_Spec.m_ColorAttachments.size(); i++)
		{
			if(m_Spec.m_ColorAttachments[i] != FramebufferTextureFormat::None)
			{
				const DXGI_FORMAT& colorFormat = ToDXGIFormat(m_Spec.m_ColorAttachments[i]);
				if(colorFormat == DXGI_FORMAT_UNKNOWN) { std::cerr << "Unsupported Framebuffer Format" << std::endl; return; }

				
				D3D11_TEXTURE2D_DESC textureDescription = {};
				textureDescription.Width = m_Spec.m_Width; textureDescription.Height = m_Spec.m_Height;
				textureDescription.MipLevels = 1; textureDescription.ArraySize = 1;
				textureDescription.Format = colorFormat;
				textureDescription.SampleDesc.Count = 1;
				textureDescription.Usage = D3D11_USAGE_DEFAULT;
				textureDescription.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

				ID3D11Texture2D* colorTexture = nullptr;
				device->CreateTexture2D(&textureDescription, nullptr, &colorTexture);

				ID3D11RenderTargetView* rtv = nullptr;
				device->CreateRenderTargetView(colorTexture, nullptr, &rtv);

				ID3D11ShaderResourceView* srv = nullptr;
				device->CreateShaderResourceView(colorTexture, nullptr, &srv);


				colorTexture->Release();

				m_ColorSRVs[i] = srv;
				m_ColorRTVs[i] = rtv;

				std::string suffix = "[" + std::to_string(i) + "]: " + m_Spec.m_Name;

				DX11Debug::SetObjectDebugName(colorTexture, "Framebuffer Colour Texture " + suffix);
				DX11Debug::SetObjectDebugName(rtv,			"Framebuffer RTV " + suffix);
				DX11Debug::SetObjectDebugName(srv,			"Framebuffer SRV " + suffix);
			}
		}


		const DXGI_FORMAT& depthFormat = ToDXGIDepthFormat(m_Spec.m_DepthAttachment);
		if (depthFormat != DXGI_FORMAT_UNKNOWN)
		{	
			D3D11_TEXTURE2D_DESC depthDescription = {};
			depthDescription.Width = m_Spec.m_Width; depthDescription.Height = m_Spec.m_Height;
			depthDescription.MipLevels = 1;
			depthDescription.ArraySize = 1;
			//depthDescription.Format = depthFormat;
			depthDescription.Format = DXGI_FORMAT_R32_TYPELESS;
			depthDescription.SampleDesc.Count = 1;
			depthDescription.Usage = D3D11_USAGE_DEFAULT;
			depthDescription.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

			ID3D11Texture2D* depthTex = nullptr;
			device->CreateTexture2D(&depthDescription, nullptr, &depthTex);

			D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilDesc = {};
			depthStencilDesc.Flags = 0;
			depthStencilDesc.Format = DXGI_FORMAT_D32_FLOAT;
			depthStencilDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

			device->CreateDepthStencilView(depthTex, &depthStencilDesc, &m_DSV);

			D3D11_SHADER_RESOURCE_VIEW_DESC depthShaderViewDesc = {};
			depthShaderViewDesc.Format = DXGI_FORMAT_R32_FLOAT;
			depthShaderViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
			depthShaderViewDesc.Texture2D.MipLevels = 1;

 			device->CreateShaderResourceView(depthTex, &depthShaderViewDesc, &m_DSRV);

			D3D11_SAMPLER_DESC samplerDesc = {};
			samplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
			samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
			samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
			samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
			samplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
			samplerDesc.MinLOD = 0;
			samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
			device->CreateSamplerState(&samplerDesc, &m_DBSamplerState);

			depthTex->Release();

			DX11Debug::SetObjectDebugName(depthTex, "Depth Texture: " + m_Spec.m_Name);
			DX11Debug::SetObjectDebugName(m_DSV, "Depth Stencil: " + m_Spec.m_Name);
			DX11Debug::SetObjectDebugName(m_DSRV, "Depth SRV: " + m_Spec.m_Name );
			DX11Debug::SetObjectDebugName(m_DBSamplerState, "Depth Sampler: " + m_Spec.m_Name);
		}
		else
		{
			std::cerr << "Unsupported Depth Buffer Format" << std::endl; return;
		}
	}

	void DX11Framebuffer::BindDepthBufferAsTexture(unsigned int slot)
	{
		DX11RendererContext::GetContext()->GetImmediateContext()->PSSetShaderResources(slot, 1, &m_DSRV);
		DX11RendererContext::GetContext()->GetImmediateContext()->PSSetSamplers(slot, 1, &m_DBSamplerState);
	}

	void DX11Framebuffer::Release()
	{
		for (auto& rtv : m_ColorRTVs)
		{
			if (rtv)
			{
				rtv->Release();
				rtv = nullptr;
			}
		}
		m_ColorRTVs.clear();

		for (auto& srv : m_ColorSRVs)
		{
			if (srv)
			{
				srv->Release();
				srv = nullptr;
			}
		}
		m_ColorSRVs.clear();

		if (m_DSV)
		{
			m_DSV->Release();
			m_DSV = nullptr;
		}
	}
}