#include "dsp56kEmu/audio.h"
#include "dsp56kEmu/memory.h"

#include <cstdio>
#include <cstdlib>
#include <thread>

#ifdef __linux__
#include <cerrno>
#include <sys/mman.h>
#endif

using namespace dsp56k;

static void check(bool result, const char* message)
{
	if (!result)
	{
		std::fprintf(stderr, "FAIL: %s\n", message);
		std::exit(1);
	}
}

static void testMmu(TWord value)
{
	constexpr TWord bridge = 0x080000;
	constexpr TWord externalEnd = 0x800000;
	MemoryBuffer memory(externalEnd, bridge, bridge, {});
	check(memory.isValid(), "map microQ DSP memory");
	check(memory.ptrX()[bridge] == 0x444444, "fresh instance has independent SRAM");

	memory.ptrX()[bridge] = value;
	check(memory.ptrY()[bridge] == value && memory.ptrP()[bridge] == value, "X/Y/P share external SRAM");
	memory.ptrX()[1] = value;
	check(memory.ptrY()[1] == 0 && memory.ptrP()[1] == 0, "internal RAM is separate");
	memory.ptrP()[externalEnd] = value;
	check(memory.ptrX()[externalEnd] == value, "scratch views have the same backing");
}

static void testBatchWrite()
{
	RingBuffer<unsigned, 4, true> ring;
	for (unsigned i = 0; i < 3; ++i)
	{
		ring.push_back(i);
		check(ring.pop_front() == i, "advance ring to the wrap boundary");
	}
	ring.emplace_back(3, [](size_t index, unsigned& entry) {
		entry = static_cast<unsigned>(index) + 10;
	});
	ring.pop_front(3, [](size_t index, unsigned entry) {
		check(entry == index + 10, "preserve each entry of a batch write across wraparound");
	});
	check(ring.empty(), "drain ring after a batch write");
}

template<typename Frame>
static void testAudioRing()
{
	Audio::AudioRing<Frame> ring;
	constexpr size_t frames = Audio::RingBufferSize * 2 + 19;
	auto slots = [](size_t frame) {
		return frame % 4 == 0 ? 0u : frame % 4 == 1 ? 2u : Audio::MaxSlotsPerFrame;
	};
	std::thread producer([&] {
		for (size_t i = 0; i < frames; ++i)
		{
			ring.emplace_back([&](Frame& frame) {
				frame.resize(slots(i));
				for (size_t s = 0; s < frame.size(); ++s)
					for (size_t w = 0; w < frame[s].size(); ++w)
						frame[s][w] = static_cast<TWord>((i << 8) | (s << 3) | w);
			});
		}
	});

	auto verify = [&](size_t i, const Frame& frame) {
		check(frame.size() == slots(i), "preserve DSP frame slot count");
		for (size_t s = 0; s < frame.size(); ++s)
			for (size_t w = 0; w < frame[s].size(); ++w)
				check(frame[s][w] == static_cast<TWord>((i << 8) | (s << 3) | w), "preserve DSP slot data");
	};
	verify(0, ring.pop_front());
	for (size_t i = 1; i < frames;)
	{
		const auto batch = std::min(frames - i, size_t{47});
		ring.pop_front(batch, [&](size_t j, const Frame& frame) { verify(i + j, frame); });
		i += batch;
	}
	producer.join();
	check(ring.empty(), "drain audio ring after wraparound");
}

#ifdef __linux__
static void testPartialMapping()
{
	constexpr size_t viewSize = 64 * 1024;
	MmuHelper mmu;
	auto* base = mmu.reserveAddressRange(3 * viewSize);
	check(base && mmu.createBackingStore(viewSize), "reserve range and backing");
	auto* unused = base + viewSize;
	check(mmu.mapRegion(0, viewSize, base, true) == base, "map first view");
	check(!mmu.mapRegion(1, viewSize, unused, true), "reject unaligned backing offset");
	mmu.releaseAll();

	unsigned char resident = 0;
	check(mincore(base, 1, &resident) == -1 && errno == ENOMEM, "release mapped view");
	check(mincore(unused, 1, &resident) == -1 && errno == ENOMEM, "release unused reservation");
}

static void testDemandPaging()
{
	constexpr size_t viewSize = 64 * 1024;
	MmuHelper mmu;
	auto* base = mmu.reserveAddressRange(viewSize);
	check(base && mmu.createBackingStore(viewSize), "reserve cold range and backing");
	check(mmu.mapRegion(0, viewSize, base, true) == base, "map cold view");
	// One byte is enough to query the first host page, regardless of its size.
	unsigned char resident = 0;
	check(mincore(base, 1, &resident) == 0 && !(resident & 1), "cold view has no resident page");
	*static_cast<volatile uint8_t*>(base) = 42;
	check(mincore(base, 1, &resident) == 0 && (resident & 1), "first write faults in the page");
}
#endif

int main()
{
	testBatchWrite();
	testAudioRing<Audio::RxFrame>();
	testAudioRing<Audio::TxFrame>();
	for (TWord cycle = 0; cycle < 4; ++cycle)
	{
		std::thread first(testMmu, cycle + 1);
		testMmu(cycle + 5);
		first.join();
	}

	const DefaultMemoryValidator validator;
	// The DSP bridge is smaller than the host page size, forcing the software path.
	Memory fallback(validator, 64, 256, 32);
	check(!fallback.hasMmuSupport(), "use software RAM after a mapping failure");
	check(fallback.get(MemArea_X, 33) == 0, "software RAM is zero initialized");
	check(fallback.set(MemArea_X, 33, 42) && fallback.get(MemArea_Y, 33) == 42, "software RAM preserves the bridge");

#ifdef __linux__
	testPartialMapping();
	testDemandPaging();
	if (mlockall(MCL_FUTURE) == 0)
	{
		testDemandPaging();
		check(munlockall() == 0, "restore default page locking");
	}
	else
	{
		std::puts("SKIP: MCL_FUTURE is unavailable");
	}
#endif
	std::printf("PASS: DSP memory and RX/TX wraparound, %u audio frames\n", Audio::RingBufferSize);
}
