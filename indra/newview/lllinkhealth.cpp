/**
 * @file lllinkhealth.cpp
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
#include "llviewerprecompiledheaders.h"
#include "lllinkhealth.h"
#include "llagent.h"
#include "llappviewer.h"
#include "llfontgl.h"
#include "llformat.h"
#include "llstartup.h"
#include "llstatusbar.h"
#include "llnavigationbar.h"
#include "lltrans.h"
#include "llui.h"
#include "llviewerregion.h"
#include "message.h"
namespace
{
const F32 LINK_STALL_AFTER = 5.f;
const S32 LINK_PAD_X = 12;
const S32 LINK_ICON = 16;
const S32 LINK_ICON_GAP = 6;
const S32 LINK_PILL_HEIGHT = 28;
S32 linkStallSeconds()
{
	if (LLStartUp::getStartupState() != STATE_STARTED)
	{
		return -1;
	}
	if (gAgent.getTeleportState() != LLAgent::TELEPORT_NONE)
	{
		return -1;
	}
	LLViewerRegion* region = gAgent.getRegion();
	if (!region || !gMessageSystem)
	{
		return -1;
	}
	LLCircuitData* cdp = gMessageSystem->mCircuitInfo.findCircuit(region->getHost());
	if (!cdp)
	{
		return -1;
	}
	const F64 last = cdp->getLastPacketInTime().value();
	if (!(last > 0.0))
	{
		return -1;
	}
	const F64 age = LLMessageSystem::getMessageTimeSeconds().value() - last;
	if (!(age >= (F64)LINK_STALL_AFTER))
	{
		return -1;
	}
	return (S32)age;
}
}
LLLinkHealth* gLinkHealth = NULL;
LLLinkHealth::LLLinkHealth(const std::string& name, const LLRect& rect)
:	LLPanel(name, rect, FALSE),
	mSeconds(-1)
{
	setMouseOpaque(FALSE);
	setIsChrome(TRUE);
	setBackgroundVisible(FALSE);
	setBackgroundOpaque(FALSE);
	setFollowsNone();
	setVisible(FALSE);
}
LLLinkHealth::~LLLinkHealth()
{
	if (gLinkHealth == this)
	{
		gLinkHealth = NULL;
	}
}
void LLLinkHealth::update()
{
	const S32 seconds = linkStallSeconds();
	if (seconds < 0)
	{
		mSeconds = -1;
		mText.clear();
		if (getVisible())
		{
			setVisible(FALSE);
		}
		return;
	}
	if (mSeconds != seconds)
	{
		mSeconds = seconds;
		LLStringUtil::format_map_t args;
		args["[SECONDS]"] = llformat("%d", seconds);
		mText = LLTrans::getString("LinkHealthStalled", args);
	}
	if (!getVisible())
	{
		setVisible(TRUE);
	}
	updatePosition();
}
void LLLinkHealth::updatePosition()
{
	LLView* parent = getParent();
	if (!parent)
	{
		return;
	}
	const LLFontGL* font = LLFontGL::getFontSansSerif();
	S32 text_w = font ? font->getWidth(mText) : 0;
	const S32 parent_w = parent->getRect().getWidth();
	const S32 parent_h = parent->getRect().getHeight();
	const S32 margin = LLFloatingBarStyle::margin();
	S32 width = LINK_PAD_X + LINK_ICON + LINK_ICON_GAP + text_w + LINK_PAD_X;
	const S32 max_w = llmax(LINK_PILL_HEIGHT, parent_w - 2 * margin);
	if (width > max_w)
	{
		width = max_w;
	}
	S32 chrome_bottom = parent_h - margin;
	if (gStatusBar && gStatusBar->getVisible() && gStatusBar->getParent() == parent)
	{
		chrome_bottom = llmin(chrome_bottom, gStatusBar->getRect().mBottom);
	}
	if (gNavigationBar && gNavigationBar->getVisible() && gNavigationBar->getParent() == parent)
	{
		chrome_bottom = llmin(chrome_bottom, gNavigationBar->getRect().mBottom);
	}
	const S32 top = chrome_bottom - LLFloatingBarStyle::BAR_GAP;
	const S32 left = (parent_w - width) / 2;
	const LLRect next(left, top, left + width, top - LINK_PILL_HEIGHT);
	if (getRect() != next)
	{
		setRect(next);
	}
}
void LLLinkHealth::draw()
{
	if (!getVisible() || mText.empty())
	{
		return;
	}
	const F32 blink = 0.45f + 0.40f * (0.5f + 0.5f * sinf((F32)gFrameTimeSeconds * 4.f));
	const LLColor4 alert(0.92f, 0.28f, 0.28f, blink);
	const LLRect& rect = getLocalRect();
	mStyle.drawPill(rect, LLFloatingBarStyle::barColor());
	LLUIImagePtr border = LLUI::getUIImage("Floating_Pill_Border");
	if (border.notNull())
	{
		LLColor4 rim = alert;
		rim.mV[VALPHA] *= 0.55f;
		border->draw(rect, rim);
	}
	const S32 height = rect.getHeight();
	const S32 icon_y = (height - LINK_ICON) / 2;
	LLUIImagePtr icon = LLUI::getUIImage("floating_ui/wifi_off.png");
	if (icon.notNull())
	{
		icon->draw(LINK_PAD_X, icon_y, LINK_ICON, LINK_ICON, alert);
	}
	const LLFontGL* font = LLFontGL::getFontSansSerif();
	if (font)
	{
		const S32 text_x = LINK_PAD_X + LINK_ICON + LINK_ICON_GAP;
		const S32 max_pixels = llmax(0, rect.getWidth() - text_x - LINK_PAD_X);
		const LLColor4 text = LLUI::sColorsGroup->getColor("LabelTextColor");
		font->renderUTF8(mText, 0,
			(F32)text_x,
			(F32)(height / 2),
			text,
			LLFontGL::LEFT,
			LLFontGL::VCENTER,
			LLFontGL::NORMAL,
			LLFontGL::DROP_SHADOW_SOFT,
			S32_MAX,
			max_pixels,
			NULL,
			true);
	}
}
