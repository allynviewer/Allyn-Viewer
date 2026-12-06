/**
 * @file lllinkhealth.h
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
#ifndef LL_LLLINKHEALTH_H
#define LL_LLLINKHEALTH_H
#include "llpanel.h"
#include "llfloatingbarstyle.h"
class LLLinkHealth : public LLPanel
{
public:
	LLLinkHealth(const std::string& name, const LLRect& rect);
	virtual ~LLLinkHealth();
	void update();
	void draw() override;
private:
	void updatePosition();
	S32 mSeconds;
	std::string mText;
	LLFloatingBarStyle mStyle;
};
extern LLLinkHealth* gLinkHealth;
#endif
