#include "audio.h"

#include <cstdio>
#include <cstdlib>

namespace dsp56k
{
	Audio::Audio(const bool _useRingBuffers/* = true*/)
		: m_callback(nullptr)
		, m_useRingBuffers(_useRingBuffers)
		, m_logSlots(std::getenv("VAVRA_DSP_SLOT_LOG") != nullptr)
	{
		setCallback({});

		if(_useRingBuffers)
		{
			setReadRxCallback([this](uint64_t& _frameIndex, RxFrame& _values)
			{
				m_audioInputs.waitNotEmpty();
				_values = m_audioInputs.pop_front();
				++_frameIndex;
			});

			setWriteTxCallback([this](uint64_t& _frameIndex, const TxFrame& _values)
			{
				m_audioOutputs.waitNotFull();
				m_audioOutputs.push_back(_values);
				++_frameIndex;
				(*m_callback.load(std::memory_order_acquire))(this);
			});
		}
	}

	Audio::~Audio()
	{
		if (m_logSlots && (m_maxInputSlots || m_maxOutputSlots))
			std::fprintf(stderr, "Vavra DSP audio %p: maximum RX slots %u, TX slots %u\n",
				static_cast<void*>(this), m_maxInputSlots, m_maxOutputSlots);
	}

	void Audio::terminate()
	{
		m_terminated.store(true, std::memory_order_release);

		setCallback([](Audio*) {});

		if (m_useRingBuffers)
		{
			while(true)
			{
				if(m_audioOutputs.size() > (m_audioOutputs.capacity()>>1))
					m_audioOutputs.pop_front();
				else if(m_audioInputs.size() < (m_audioInputs.capacity()>>1))
					m_audioInputs.push_back({});
				else
					break;
			}
		}
	}

	void Audio::readRXimpl(RxFrame& _values)
	{
		if (m_terminated.load(std::memory_order_acquire))
			return;
		if (const auto* cb = m_readRxCallback.load(std::memory_order_acquire); cb && *cb)
		{
			(*cb)(m_readFrameIndex, _values);
			if (m_logSlots && _values.size() > m_maxInputSlots)
				m_maxInputSlots = _values.size();
		}
	}

	void Audio::writeTXimpl(const TxFrame& _values)
	{
		if (m_terminated.load(std::memory_order_acquire))
			return;
		if (m_logSlots && _values.size() > m_maxOutputSlots)
			m_maxOutputSlots = _values.size();
		if (const auto* cb = m_writeTxCallback.load(std::memory_order_acquire); cb && *cb)
			(*cb)(m_writeFrameIndex, _values);
	}
}
