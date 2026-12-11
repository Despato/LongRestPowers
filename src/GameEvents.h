#pragma once

// CommonLibSSE-NG forward-declares RE::TESSleepStartEvent (ScriptEventSourceHolder.h)
// but never defines it. The layout below follows SKSE's GameEvents.h.
//
// The plugin never reads these fields: it only needs to know that sleep began.
// So even if the layout is wrong, nothing breaks. Confirm it during the M0 spike
// before relying on startTime or endTime.
namespace RE
{
	struct TESSleepStartEvent
	{
	public:
		// members
		float startTime;  // 00 - game days passed when sleep began
		float endTime;    // 04 - game days passed at the requested wake time
	};
	static_assert(sizeof(TESSleepStartEvent) == 0x8);
}
