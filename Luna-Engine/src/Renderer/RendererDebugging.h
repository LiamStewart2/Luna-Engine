#pragma once

#include <memory>

namespace Luna
{
	class IScopedGpuEvent
	{
	public:
		virtual ~IScopedGpuEvent() = default;
		static std::shared_ptr<IScopedGpuEvent> Create(void* device, const wchar_t* name);
	};
}