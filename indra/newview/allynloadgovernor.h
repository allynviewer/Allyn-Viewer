/**
 * @file allynloadgovernor.h
 * @brief Shared, thread-safe load governor for texture fetch/decode/create.
 *
 * Modifications Copyright (C) 2026 - Allyn Viewer
 *
 * Second Life Viewer Source Code
 * The source code in this file ("Source Code") is provided by Linden Lab
 * to you under the terms of the GNU General Public License, version 2.0
 * ("GPL"), unless you have obtained a separate licensing agreement
 * ("Other License"), formally executed by you and Linden Lab.  Terms of
 * the GPL can be found in doc/GPL-license.txt in this distribution, or
 * online at http://secondlife.com/developers/opensource/gplv2
 *
 * There are special exceptions to the terms and conditions of the GPL as
 * it is applied to this Source Code. View the full text of the exception
 * in the file doc/FLOSS-exception.txt in this software distribution, or
 * online at
 * http://secondlife.com/developers/opensource/flossexception
 *
 * By copying, modifying or distributing this software, you acknowledge
 * that you have read and understood your obligations described above,
 * and agree to abide by those obligations.
 *
 * ALL LINDEN LAB SOURCE CODE IS PROVIDED "AS IS." LINDEN LAB MAKES NO
 * WARRANTIES, EXPRESS, IMPLIED OR OTHERWISE, REGARDING ITS ACCURACY,
 * COMPLETENESS OR PERFORMANCE.
 */
#ifndef ALLYN_LOAD_GOVERNOR_H
#define ALLYN_LOAD_GOVERNOR_H
#include <atomic>
#include "stdtypes.h"
namespace AllynLoad
{
	struct State
	{
		std::atomic<F32> scale;
		std::atomic<S32> http_max;
		std::atomic<S64> raw_limit;
		std::atomic<bool> focused;
		std::atomic<F32> work_ms;      // frame work time (excludes sleep)
		std::atomic<F32> grace_until;  // frame time until which grace period applies
		State() : scale(1.f), http_max(12), raw_limit((S64)512 * 1024 * 1024), focused(true), work_ms(16.f), grace_until(0.f) {}
	};
	inline State& state() { static State s; return s; }
	inline F32 scale() { return state().scale.load(std::memory_order_relaxed); }
	inline bool focused() { return state().focused.load(std::memory_order_relaxed); }
	inline F32 work_ms() { return state().work_ms.load(std::memory_order_relaxed); }
	inline F32 grace_until() { return state().grace_until.load(std::memory_order_relaxed); }
	inline void set_work_ms(F32 v) { state().work_ms.store(v, std::memory_order_relaxed); }
	inline void set_grace_until(F32 v) { state().grace_until.store(v, std::memory_order_relaxed); }
	// Decode concurrency. Never let a focused viewer drop below 2 slots, otherwise
	// refines (the passes that make an already visible texture sharp) queue up
	// behind every first-show and the screen stays blurry for minutes.
	inline S32 decodeSlots(S32 slots)
	{
		S32 eff = (S32)(slots * scale() + 0.5f);
		S32 floor = focused() ? 2 : 1;
		return eff < floor ? floor : eff;
	}
}
#endif
