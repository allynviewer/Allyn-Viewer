/**
 * @file llassetfetchrank.h
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Copyright (C) 2026 - Allyn Viewer
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 * $/LicenseInfo$
 */
#ifndef LL_LLASSETFETCHRANK_H
#define LL_LLASSETFETCHRANK_H
#include "llatomic.h"
namespace AllynAssetRank
{
	const U32 NOTHING_SHOWN = 100000;
	const U32 MOST_PX = 50000;
	const U32 URGENT = NOTHING_SHOWN * 3;
	inline U32 clampPx(F32 px)
	{
		if (px < 1.f)
		{
			return 1;
		}
		if (px > (F32)MOST_PX)
		{
			return MOST_PX;
		}
		return (U32)px;
	}
	inline U32 meshRank(F32 px)
	{
		return clampPx(px * 2.f) + NOTHING_SHOWN;
	}
	inline U32 textureRank(F32 px, bool shown)
	{
		U32 rank = clampPx(px);
		if (!shown)
		{
			rank += NOTHING_SHOWN;
		}
		return rank;
	}
	inline U32 nearBias(F32 dist, F32 draw)
	{
		if (!(draw > 1.f))
		{
			draw = 64.f;
		}
		if (!(dist >= 0.f))
		{
			return 0;
		}
		if (dist > draw)
		{
			dist = draw;
		}
		return (U32)((1.f - (dist / draw)) * (F32)NOTHING_SHOWN);
	}
	inline U32 decodeScore(F32 px, bool first, bool wear, bool own, bool zoom, bool full_refine, F32 dist, F32 draw, F32 waited_sec)
	{
		U32 near_b = (dist >= 0.f) ? nearBias(dist, draw) : 0;
		bool nearby = dist >= 0.f && dist < 16.f;
		bool close = nearby || zoom;
		U32 score = clampPx(px) + near_b;
		if (first)
		{
			score += NOTHING_SHOWN / 5;
		}
		U32 band;
		if (own && first)
		{
			band = 0x70000000u;
		}
		else if (wear && first && close)
		{
			band = 0x60000000u;
		}
		else if (first && nearby)
		{
			band = 0x50000000u;
		}
		else if (wear && first)
		{
			band = 0x30000000u;
		}
		else if (first)
		{
			band = 0x28000000u;
		}
		else if (own && !full_refine)
		{
			band = 0x18000000u;
		}
		else if ((wear || zoom) && close && !full_refine)
		{
			band = 0x14000000u;
		}
		else if (!full_refine)
		{
			band = 0x10000000u;
		}
		else if (own)
		{
			band = 0x5C000000u;
		}
		else if (waited_sec >= 3.f && (close || px >= 64.f))
		{
			band = 0x58000000u;
		}
		else if (waited_sec >= 1.f && (close || px >= 64.f))
		{
			band = 0x4C000000u;
		}
		else if (close || px >= 96.f)
		{
			band = 0x2C000000u;
		}
		else if (px >= 64.f)
		{
			band = 0x20000000u;
		}
		else
		{
			band = 0x08000000u;
		}
		score += band;
		if (!own && !wear && !zoom && waited_sec >= 8.f && score < 0x50000000u)
		{
			U32 room = 0x50000000u - score;
			U32 lift = 0x04000000u;
			score += (room > lift) ? lift : (room - 1u);
		}
		return score;
	}
	inline U32 fetchRank(F32 px, bool shown, bool ahead, F32 dist = -1.f, F32 draw = 0.f)
	{
		U32 rank = clampPx(px);
		if (dist >= 0.f)
		{
			rank += nearBias(dist, draw);
			if (!shown)
			{
				rank += NOTHING_SHOWN / 5;
			}
		}
		else if (!shown)
		{
			rank += NOTHING_SHOWN;
		}
		if (!ahead)
		{
			return rank;
		}
		const U32 bonus = 1;
		if (rank >= URGENT || URGENT - rank <= bonus)
		{
			return URGENT - 1;
		}
		return rank + bonus;
	}
	inline LLAtomicU32& textureWaitRank()
	{
		static LLAtomicU32 rank(0);
		return rank;
	}
	inline LLAtomicU32& meshWaitRank()
	{
		static LLAtomicU32 rank(0);
		return rank;
	}
	inline LLAtomicU32& meshGateRank()
	{
		static LLAtomicU32 rank(0);
		return rank;
	}
	inline LLAtomicS32& meshHttpRoom()
	{
		static LLAtomicS32 room(0);
		return room;
	}
}
#endif
