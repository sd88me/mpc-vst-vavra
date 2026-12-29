#include "wHardware.h"

#include "dsp56kEmu/audio.h"

#include "synthLib/midiBufferParser.h"

#include "hardwareLib/sciMidi.h"

#include "mc68k/mc68k.h"

namespace wLib
{
	constexpr uint32_t g_syncEsaiFrameRate = 8;
	constexpr uint32_t g_syncHaltDspEsaiThreshold = 16;
	constexpr uint32_t g_offlineDspLead = 4;

	static_assert((g_syncEsaiFrameRate & (g_syncEsaiFrameRate - 1)) == 0, "esai frame sync rate must be power of two");
	static_assert(g_syncHaltDspEsaiThreshold >= g_syncEsaiFrameRate * 2, "esai DSP halt threshold must be greater than two times the sync rate");

	Hardware::Hardware(const double& _samplerate) : m_samplerateInv(1.0 / _samplerate)
	{
	}

	void Hardware::haltDSP()
	{
		if(m_haltDSP)
			return;

		std::lock_guard uLockHalt(m_haltDSPmutex);
		m_haltDSP = true;
	}

	void Hardware::resumeDSP()
	{
		if(!m_haltDSP)
			return;

		{
			std::lock_guard uLockHalt(m_haltDSPmutex);
			m_haltDSP = false;
		}
		m_haltDSPcv.notify_one();
	}

	void Hardware::ucYieldLoop(const std::function<bool()>& _continue)
	{
		const auto dspHalted = m_haltDSP;

		resumeDSP();

		// Let the DSP make progress when the UC waits on a peripheral. In offline
		// mode it can only advance a short distance from the UC's last check.
		bool waits = false;
		uint32_t lastCheckedFrame = 0;

		while(!m_terminateUcThread)
		{
			// Use the frame from before the predicate. A descheduled UC must not grant
			// audio that advanced while it was unable to check the peripheral.
			const auto checkedFrame = getEsaiFrameIndex();
			if(!_continue())
				break;

			if(!waits)
			{
				waits = true;
				lastCheckedFrame = checkedFrame;
				m_ucWaitFrame.store(checkedFrame);
				setUcWaitsForDsp(true);
			}
			else if(m_offlineTiming.load() && checkedFrame != lastCheckedFrame)
			{
				lastCheckedFrame = checkedFrame;
				m_ucWaitFrame.store(checkedFrame);
				wakeDspIfWaiting();
			}

			// Spin while the audio thread is actively processing a buffer -
			// latency here is critical because the audio callback is blocked
			// on DSP output and any UC sleep delays DSP progress.
			// Also spin pre-boot (m_esaiFrameIndex == 0), when nothing will
			// ever notify m_processAudioCv.
			if(m_processAudio.load(std::memory_order_acquire) || m_esaiFrameIndex == 0)
			{
				std::this_thread::yield();
			}
			else
			{
				// Idle between audio buffers: the DSP is blocked on its
				// output ring being full, so the UC's wait condition can't
				// resolve until audio processing resumes. Sleep until then.
				std::unique_lock uLock(m_processAudioMutex);
				if(!m_processAudio.load(std::memory_order_acquire) && !m_terminateUcThread)
					m_processAudioCv.wait(uLock);
			}
		}

		if(waits)
			setUcWaitsForDsp(false);

		if(dspHalted)
			haltDSP();
	}

	void Hardware::requestUcTermination()
	{
		{
			std::lock_guard lock(m_processAudioMutex);
			m_terminateUcThread = true;
		}
		{
			std::lock_guard lock(m_haltDSPmutex);
			m_ucGranting = false;
		}
		m_haltDSPcv.notify_all();
		m_processAudioCv.notify_all();
	}

	void Hardware::ucThreadTerminated()
	{
		{
			std::lock_guard lock(m_haltDSPmutex);
			m_haltDSP = false;
			m_ucGranting = false;
		}
		m_haltDSPcv.notify_all();
	}

	void Hardware::grantFrame(const uint32_t _frame)
	{
		m_ucGrantedFrame = _frame;

		// the first grant turns the limit on, under the mutex so that it cannot undo requestUcTermination
		if(!m_ucGranting)
		{
			std::lock_guard lock(m_haltDSPmutex);
			m_ucGranting = !m_terminateUcThread;
		}

		wakeDspIfWaiting();
	}

	void Hardware::setUcWaitsForDsp(const bool _wait)
	{
		m_ucWaitsForDsp = _wait;
		if(_wait)
			wakeDspIfWaiting();
	}

	void Hardware::wakeDspIfWaiting()
	{
		// The DSP sets m_dspWaitsForUc before its last check, the UC stores what it changed before it reads the flag:
		// one of the two sees the other, so the UC takes the mutex only when the DSP waits. Taking it keeps the notify
		// from falling between the DSP's check and its wait. A DSP that the UC halts waits for resumeDSP instead
		if(!m_dspWaitsForUc || m_haltDSP)
			return;
		{
			std::lock_guard lock(m_haltDSPmutex);
		}
		m_haltDSPcv.notify_one();
	}

	bool Hardware::dspHeldByGrant() const
	{
		if(!m_ucGranting)
			return false;
		if(m_ucWaitsForDsp)
			return m_offlineTiming && getEsaiFrameIndex() - m_ucWaitFrame > g_offlineDspLead;
		const auto lead = m_offlineTiming ? g_offlineDspLead : g_syncHaltDspEsaiThreshold;
		return getEsaiFrameIndex() - m_ucGrantedFrame > lead;
	}

	void Hardware::setOfflineTiming(const bool _offline)
	{
		if(m_offlineTiming.load() == _offline)
			return;
		m_offlineTiming.store(_offline);
		if(!_offline)
			wakeDspIfWaiting();
	}

	bool Hardware::dspMayRun() const
	{
		return !m_haltDSP && !dspHeldByGrant();
	}

	void Hardware::beginProcessAudio()
	{
		m_midiIn.refill();

		{
			std::lock_guard lock(m_processAudioMutex);
			m_processAudio.store(true, std::memory_order_release);
		}
		m_processAudioCv.notify_all();
	}

	void Hardware::endProcessAudio()
	{
		m_processAudio.store(false, std::memory_order_release);
	}

	void Hardware::sendMidi(const synthLib::SMidiEvent& _ev)
	{
		m_midiIn.push_back(_ev);
	}

	bool Hardware::hasPendingMidiInput()
	{
		return m_midiIn.hasPendingInput() || getMidi().hasPendingInput();
	}

	void Hardware::receiveMidi(std::vector<uint8_t>& _data)
	{
		getMidi().read(_data);
	}

	void Hardware::onEsaiCallback(dsp56k::Audio& _audio)
	{
		++m_esaiFrameIndex;

		processMidiInput();

		if((m_esaiFrameIndex & (g_syncEsaiFrameRate-1)) == 0)
			m_esaiFrameAddedCv.notify_one();

		m_processAudioCv.notify_all();

		m_requestedFramesAvailableMutex.lock();

		if(m_requestedFrames && _audio.getAudioOutputs().size() >= m_requestedFrames)
		{
			m_requestedFramesAvailableMutex.unlock();
			m_requestedFramesAvailableCv.notify_one();
		}
		else
		{
			m_requestedFramesAvailableMutex.unlock();
		}

		std::unique_lock uLock(m_haltDSPmutex);

		if(dspMayRun())
			return;

		// the UC may wait for a frame while the DSP is about to wait for the UC: wake it, under its mutex so that the
		// wakeup cannot fall between its check and its wait
		uLock.unlock();
		{
			std::lock_guard lock(m_esaiFrameAddedMutex);
		}
		m_esaiFrameAddedCv.notify_one();
		uLock.lock();

		// set before the check in wait(), see wakeDspIfWaiting
		m_dspWaitsForUc = true;
		m_haltDSPcv.wait(uLock, [&]{ return dspMayRun(); });
		m_dspWaitsForUc = false;
	}

	void Hardware::syncUcToDSP()
	{
		if(m_remainingUcCycles > 0)
			return;

		// we can only use ESAI to clock the uc once it has been enabled
		if(m_esaiFrameIndex <= 0)
			return;

		if(m_esaiFrameIndex == m_lastEsaiFrameIndex)
		{
			resumeDSP();
			std::unique_lock uLock(m_esaiFrameAddedMutex);
			m_esaiFrameAddedCv.wait(uLock, [this]{return m_esaiFrameIndex > m_lastEsaiFrameIndex;});
		}

		const auto esaiFrameIndex = getEsaiFrameIndex();

		const auto ucClock = getUc().getSim().getSystemClockHz();

		const double ucCyclesPerFrame = static_cast<double>(ucClock) * m_samplerateInv;

		const auto esaiDelta = esaiFrameIndex - m_lastEsaiFrameIndex;

		// if the UC consumed more cycles than it was allowed to, remove them from remaining cycles
		m_remainingUcCyclesD += static_cast<double>(m_remainingUcCycles);

		// add cycles for the ESAI time that has passed
		m_remainingUcCyclesD += ucCyclesPerFrame * static_cast<double>(esaiDelta);

		// set new remaining cycle count
		m_remainingUcCycles = static_cast<int64_t>(m_remainingUcCyclesD);

		// and consume them
		m_remainingUcCyclesD -= static_cast<double>(m_remainingUcCycles);

		if(esaiDelta > g_syncHaltDspEsaiThreshold)
		{
			haltDSP();
		}
		else
		{
			resumeDSP();
		}

		m_lastEsaiFrameIndex = esaiFrameIndex;

		grantFrame(esaiFrameIndex);
	}

	void Hardware::processMidiInput()
	{
		++m_midiOffsetCounter;

		while(!m_midiIn.empty())
		{
			const auto& e = m_midiIn.front();

			if(e.offset > m_midiOffsetCounter)
				break;

			getMidi().write(e);
			m_midiIn.pop_front();
		}
	}
}
