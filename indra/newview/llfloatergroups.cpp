/** 
 * @file llfloatergroups.cpp
 * @brief LLPanelGroups class implementation
 *
 * $LicenseInfo:firstyear=2002&license=viewergpl$
 * 
 * Copyright (c) 2002-2009, Linden Research, Inc.
 * Modifications Copyright (C) 2026 - Allyn Viewer
 * 
 * Second Life Viewer Source Code
 * The source code in this file ("Source Code") is provided by Linden Lab
 * to you under the terms of the GNU General Public License, version 2.0
 * ("GPL"), unless you have obtained a separate licensing agreement
 * ("Other License"), formally executed by you and Linden Lab.  Terms of
 * the GPL can be found in doc/GPL-license.txt in this distribution, or
 * online at http://secondlifegrid.net/programs/open_source/licensing/gplv2
 * 
 * There are special exceptions to the terms and conditions of the GPL as
 * it is applied to this Source Code. View the full text of the exception
 * in the file doc/FLOSS-exception.txt in this software distribution, or
 * online at
 * http://secondlifegrid.net/programs/open_source/licensing/flossexception
 * 
 * By copying, modifying or distributing this software, you acknowledge
 * that you have read and understood your obligations described above,
 * and agree to abide by those obligations.
 * 
 * ALL LINDEN LAB SOURCE CODE IS PROVIDED "AS IS." LINDEN LAB MAKES NO
 * WARRANTIES, EXPRESS, IMPLIED OR OTHERWISE, REGARDING ITS ACCURACY,
 * COMPLETENESS OR PERFORMANCE.
 * $/LicenseInfo$
 */
#include "llviewerprecompiledheaders.h"
#include "llfloatergroups.h"
#include "roles_constants.h"
#include "hbfloatergrouptitles.h"
#include "llagent.h"
#include "llagentbenefits.h"
#include "llviewercontrol.h"
#include "llbutton.h"
#include "llfloatergroupinvite.h"
#include "llgroupactions.h"
#include "llimview.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "lltextbox.h"
#include "llfiltereditor.h"
#include "lluictrlfactory.h"
#include "lltrans.h"
#include "hippolimits.h"
using namespace LLOldEvents;
void init_group_list(LLScrollListCtrl* ctrl, const LLUUID& highlight_id, U64 powers_mask = GP_ALL_POWERS);
LLFloaterGroupPicker* LLFloaterGroupPicker::showInstance(const LLSD& seed)
{
	LLFloaterGroupPicker* pickerp = getInstance(seed);
	if (pickerp) pickerp->open();
	else pickerp = new LLFloaterGroupPicker(seed);
	return pickerp;
}
LLFloaterGroupPicker::LLFloaterGroupPicker(const LLSD& seed)
: 	LLFloater(), LLInstanceTracker<LLFloaterGroupPicker, LLUUID>(seed.asUUID()),
	mPowersMask(GP_ALL_POWERS),
	mID(seed.asUUID())
{
	LLUICtrlFactory::getInstance()->buildFloater(this, "floater_choose_group.xml");
}
LLFloaterGroupPicker::~LLFloaterGroupPicker()
{
}
void LLFloaterGroupPicker::setPowersMask(U64 powers_mask)
{
	mPowersMask = powers_mask;
	init_group_list(getChild<LLScrollListCtrl>("group list"), gAgent.getGroupID(), mPowersMask);
}
BOOL LLFloaterGroupPicker::postBuild()
{
	LLScrollListCtrl* list_ctrl = getChild<LLScrollListCtrl>("group list");
	if (list_ctrl)
	{
		init_group_list(list_ctrl, gAgent.getGroupID(), mPowersMask);
		list_ctrl->setDoubleClickCallback(onBtnOK, this);
	}
	childSetAction("OK", onBtnOK, this);
	childSetAction("Cancel", onBtnCancel, this);
	setDefaultBtn("OK");
	getChildView("OK")->setEnabled(TRUE);
	return TRUE;
}
void LLFloaterGroupPicker::removeNoneOption()
{
	LLCtrlListInterface* group_list = getChild<LLScrollListCtrl>("group list")->getListInterface();
	if(group_list)
	{
		group_list->selectByValue(LLUUID::null);
		group_list->operateOnSelection(LLCtrlListInterface::OP_DELETE);
	}
}
void LLFloaterGroupPicker::onBtnOK(void* userdata)
{
	LLFloaterGroupPicker* self = (LLFloaterGroupPicker*)userdata;
	if(self) self->ok();
}
void LLFloaterGroupPicker::onBtnCancel(void* userdata)
{
	LLFloaterGroupPicker* self = (LLFloaterGroupPicker*)userdata;
	if(self) self->close();
}
void LLFloaterGroupPicker::ok()
{
	LLCtrlListInterface *group_list = childGetListInterface("group list");
	LLUUID group_id;
	if (group_list)
	{
		group_id = group_list->getCurrentID();
	}
	mGroupSelectSignal(group_id);
	close();
}
bool LLPanelGroups::handleEvent(LLPointer<LLEvent> event, const LLSD& userdata)
{
	if (event->desc() == "new group")
	{
		reset();
		return true;
	}
	return false;
}
LLPanelGroups::LLPanelGroups() :
	LLPanel()
{
	gAgent.addListener(this, "new group");
}
LLPanelGroups::~LLPanelGroups()
{
	gAgent.removeListener(this);
}
void LLPanelGroups::setTexts()
{
	LLUICtrl* ctrl(getChild<LLUICtrl>("groupcount"));
	size_t count(gAgent.mGroups.size());
	ctrl->setTextArg("[COUNT]", llformat("%d", count));
	int maxgroups(LLAgentBenefitsMgr::current().getGroupMembershipLimit());
	ctrl->setTextArg("[MAX]", llformat("%d", maxgroups));
	ctrl->setTextArg("[LEFT]", llformat("%d", maxgroups - count));
}
void LLPanelGroups::filterGroups(const std::string& search_name)
{
	LLScrollListCtrl* group_list = getChild<LLScrollListCtrl>("group list");
	if (!group_list)
	{
		return;
	}
	if (!search_name.empty())
	{
		if (search_name.find(mLastGroupSearch) == std::string::npos)
		{
			init_group_list(group_list, gAgent.getGroupID());
		}
		std::vector<LLScrollListItem*> groups = group_list->getAllData();
		for (std::vector<LLScrollListItem*>::iterator itr = groups.begin(); itr != groups.end(); ++itr)
		{
			std::string group_name = utf8str_tolower((*itr)->getColumn(0)->getValue().asString());
			if (group_name.find(utf8str_tolower(search_name)) == std::string::npos)
			{
				group_list->deleteItems((*itr)->getValue());
			}
		}
		group_list->updateLayout();
		enableButtons();
	}
	else if (!mLastGroupSearch.empty())
	{
		init_group_list(group_list, gAgent.getGroupID());
		enableButtons();
	}
	mLastGroupSearch = search_name;
}
void LLPanelGroups::reset()
{
	setTexts();
	init_group_list(getChild<LLScrollListCtrl>("group list"), gAgent.getGroupID());
	if (!mLastGroupSearch.empty())
	{
		std::string saved = mLastGroupSearch;
		mLastGroupSearch.clear();
		filterGroups(saved);
	}
	enableButtons();
}
BOOL LLPanelGroups::postBuild()
{
	setTexts();
	LLScrollListCtrl *list = getChild<LLScrollListCtrl>("group list");
	if (list)
	{
		init_group_list(list, gAgent.getGroupID());
		list->setCommitCallback(boost::bind(&LLPanelGroups::onGroupList, this));
		list->setSortChangedCallback(boost::bind(&LLPanelGroups::onGroupSortChanged,this));
		list->setDoubleClickCallback(boost::bind(LLGroupActions::startIM, boost::bind(&LLScrollListCtrl::getCurrentID, list)));
	}
	if (LLFilterEditor* group_search = getChild<LLFilterEditor>("group_search_lineedit"))
	{
		group_search->setCommitCallback(boost::bind(&LLPanelGroups::filterGroups, this, _2));
	}
	getChild<LLUICtrl>("Activate")->setCommitCallback(boost::bind(LLGroupActions::activate, boost::bind(&LLScrollListCtrl::getCurrentID, list)));
	getChild<LLUICtrl>("Info")->setCommitCallback(boost::bind(LLGroupActions::show, boost::bind(&LLScrollListCtrl::getCurrentID, list)));
	getChild<LLUICtrl>("IM")->setCommitCallback(boost::bind(LLGroupActions::startIM, boost::bind(&LLScrollListCtrl::getCurrentID, list)));
	getChild<LLUICtrl>("Leave")->setCommitCallback(boost::bind(LLGroupActions::leave, boost::bind(&LLScrollListCtrl::getCurrentID, list)));
	getChild<LLUICtrl>("Create")->setCommitCallback(boost::bind(LLGroupActions::createGroup));
	getChild<LLUICtrl>("Search...")->setCommitCallback(boost::bind(LLGroupActions::search));
	childSetAction("Invite...", onBtnInvite, this);
	getChild<LLUICtrl>("Titles...")->setCommitCallback(boost::bind(HBFloaterGroupTitles::toggle));
	if (LLUICtrl* hide_notices = getChild<LLUICtrl>("hide_group_notices"))
	{
		hide_notices->setValue(gSavedSettings.getBOOL("AllynHideAllGroupNotices"));
		hide_notices->setCommitCallback(boost::bind(&LLPanelGroups::onHideAllGroupNotices, this));
	}
	if (LLUICtrl* hide_chat = getChild<LLUICtrl>("hide_group_chat"))
	{
		hide_chat->setValue(gSavedSettings.getBOOL("AllynHideAllGroupChats"));
		hide_chat->setCommitCallback(boost::bind(&LLPanelGroups::onHideAllGroupChats, this));
	}
	setDefaultBtn("IM");
	reset();
	return TRUE;
}
void LLPanelGroups::onHideAllGroupNotices()
{
	LLUICtrl* hide_notices = getChild<LLUICtrl>("hide_group_notices");
	if (!hide_notices)
	{
		return;
	}
	gSavedSettings.setBOOL("AllynHideAllGroupNotices", hide_notices->getValue().asBoolean());
	const std::string settings_file = gSavedSettings.getString("ClientSettingsFile");
	if (!settings_file.empty())
	{
		gSavedSettings.saveToFile(settings_file, TRUE);
	}
}
void LLPanelGroups::onHideAllGroupChats()
{
	LLUICtrl* hide_chat = getChild<LLUICtrl>("hide_group_chat");
	if (!hide_chat)
	{
		return;
	}
	gSavedSettings.setBOOL("AllynHideAllGroupChats", hide_chat->getValue().asBoolean());
	const std::string settings_file = gSavedSettings.getString("ClientSettingsFile");
	if (!settings_file.empty())
	{
		gSavedSettings.saveToFile(settings_file, TRUE);
	}
}
void LLPanelGroups::enableButtons()
{
	getChildView("Create")->setEnabled(gAgent.canJoinGroups());
	LLScrollListCtrl* group_list = getChild<LLScrollListCtrl>("group list");
	if (!group_list) return;
	LLUUID group_id;
	if (group_list->getNumSelected() == 1)
	{
		group_id = group_list->getCurrentID();
		getChildView("Activate")->setEnabled(group_id != gAgent.getGroupID());
	}
	else
	{
		getChildView("Activate")->setEnabled(FALSE);
	}
	if (group_id.notNull())
	{
		getChildView("Info")->setEnabled(TRUE);
		getChildView("IM")->setEnabled(TRUE);
		getChildView("Leave")->setEnabled(TRUE);
	}
	else
	{
		getChildView("Info")->setEnabled(FALSE);
		getChildView("IM")->setEnabled(FALSE);
		getChildView("Leave")->setEnabled(FALSE);
	}
	getChildView("Invite...")->setEnabled(group_id.notNull() && gAgent.hasPowerInGroup(group_id, GP_MEMBER_INVITE));
}
void LLPanelGroups::onBtnInvite(void* userdata)
{
	LLPanelGroups* self = (LLPanelGroups*)userdata;
	if(self) self->invite();
}
void LLPanelGroups::invite()
{
	LLCtrlListInterface *group_list = childGetListInterface("group list");
	LLUUID group_id;
	if (group_list)
	{
		group_id = group_list->getCurrentID();
	}
	LLFloaterGroupInvite::showForGroup(group_id);
}
void LLPanelGroups::onGroupSortChanged()
{
	LLScrollListCtrl *group_list = getChild<LLScrollListCtrl>("group list");
	if(!group_list)
		return;
	group_list->moveToFront(group_list->getItemIndex(LLUUID::null));
}
void LLPanelGroups::onGroupList()
{
	enableButtons();
	LLScrollListCtrl *group_list = getChild<LLScrollListCtrl>("group list");
	if(!group_list)
		return;
	LLScrollListItem *item = group_list->getFirstSelected();
	if(!item)
		return;
	const LLUUID group_id = item->getValue().asUUID();
	if(group_id.isNull())
		return;
	LLGroupData group_data;
	if(!gAgent.getGroupData(group_id,group_data))
		return;
	bool list_in_profile = item->getColumn(1)->getValue().asBoolean();
	bool receive_chat = item->getColumn(2)->getValue().asBoolean();
	bool recieve_notify = item->getColumn(3)->getValue().asBoolean();
	bool update_floaters = false;
	if(gIMMgr->getIgnoreGroup(group_id) == receive_chat)
	{
		gIMMgr->updateIgnoreGroup(group_id, !receive_chat);
		update_floaters = true;
	}
	if(	(bool)group_data.mListInProfile != list_in_profile ||
		(bool)group_data.mAcceptNotices != recieve_notify )
	{
		gAgent.setUserGroupFlags(group_id, recieve_notify, list_in_profile);
	}
	else if(update_floaters)
		update_group_floaters(group_id);
}
LLSD create_group_element(const LLGroupData *group_datap, const LLUUID &active_group, const U64 &powers_mask)
{
	if(group_datap && !((powers_mask == GP_ALL_POWERS) || ((group_datap->mPowers & powers_mask) != 0)))
		return LLSD();
	const LLUUID &id = group_datap ? group_datap->mID : LLUUID::null;
	const bool enabled = !!group_datap;
	std::string style = (group_datap && group_datap->mListInProfile) ? "BOLD" : "NORMAL";
	if(active_group == id)
	{
		style.append("|ITALIC");
	}
	LLSD element;
	element["id"] = id;
	LLSD& name_column = element["columns"][0];
	name_column["column"] = "name";
	name_column["value"] = group_datap ? group_datap->mName : LLTrans::getString("GroupsNone");
	name_column["font"] = "SANSSERIF";
	name_column["font-style"] = style;
	LLSD& show_column = element["columns"][1];
	show_column["column"] = "is_listed_group";
	show_column["type"] = "checkbox";
	show_column["enabled"] = enabled;
	show_column["value"] = enabled && group_datap->mListInProfile;
	LLSD& chat_column = element["columns"][2];
	chat_column["column"] = "is_chattable_group";
	chat_column["type"] = "checkbox";
	chat_column["enabled"] = enabled;
	chat_column["value"] = enabled && !gIMMgr->getIgnoreGroup(id);
	LLSD& notice_column = element["columns"][3];
	notice_column["column"] = "is_notice_group";
	notice_column["type"] = "checkbox";
	notice_column["enabled"] = enabled;
	notice_column["value"] = enabled && group_datap->mAcceptNotices;
	return element;
}
void init_group_list(LLScrollListCtrl* ctrl, const LLUUID& highlight_id, U64 powers_mask)
{
	LLUUID id;
	LLCtrlListInterface *group_list = ctrl->getListInterface();
	if (!group_list) return;
	const LLUUID selected_id	= group_list->getSelectedValue();
	const S32	selected_idx	= group_list->getFirstSelectedIndex();
	const S32	scroll_pos		= ctrl->getScrollPos();
	group_list->operateOnAll(LLCtrlListInterface::OP_DELETE);
	for(const auto& group : gAgent.mGroups)
	{
		LLSD element = create_group_element(&group, highlight_id, powers_mask);
		if (element.size())
		{
			group_list->addElement(element, ADD_SORTED);
			std::string dummy;
			gCacheName->getGroupName(group.mID, dummy);
		}
	}
	group_list->addElement(create_group_element(NULL, highlight_id, powers_mask), ADD_TOP);
	if(selected_id.notNull())
		group_list->selectByValue(selected_id);
	else
		group_list->selectByValue(highlight_id);
	if(selected_idx!=group_list->getFirstSelectedIndex())
		ctrl->scrollToShowSelected();
	else
		ctrl->setScrollPos(scroll_pos);
}
