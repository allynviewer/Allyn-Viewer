/** 
 * @file llviewertexturelist.cpp
 * @brief Object for managing the list of images within a region
 *
 * $LicenseInfo:firstyear=2000&license=viewergpl$
 * 
 * Copyright (c) 2000-2010, Linden Research, Inc.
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
 * $/LicenseInfo$
 * 
 */
#include "llviewerprecompiledheaders.h"
#include <sys/stat.h>
#include "llviewertexturelist.h"
#include "llmemory.h"
#include "imageids.h"
#include "llgl.h"
#include "llimagegl.h"
#include "llimagebmp.h"
#include "llimagej2c.h"
#include "llimagetga.h"
#include "llimagejpeg.h"
#include "llimagepng.h"
#include "llimageworker.h"
#include "llsdserialize.h"
#include "llsys.h"
#include "llvfs.h"
#include "llvfile.h"
#include "llvfsthread.h"
#include "llxmltree.h"
#include "message.h"
#include "lltexturecache.h"
#include "lltexturefetch.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewermedia.h"
#include "llviewerregion.h"
#include "llviewerstats.h"
#include "pipeline.h"
#include "llappviewer.h"
#include "llxuiparser.h"
#include "llagent.h"
#include "llviewerdisplay.h"
#include "llviewerwindow.h"
#include "llprogressview.h"
#include "llflexibleobject.h"
#include "llfocusmgr.h"
#include "llstartup.h"
#include "allynloadgovernor.h"
void (*LLViewerTextureList::sUUIDCallback)(void **, const LLUUID&) = NULL;
U32Bits LLViewerTextureList::sTextureBits(0);
U32 LLViewerTextureList::sTexturePackets = 0;
S32 LLViewerTextureList::sNumImages = 0;
U32 LLViewerTextureList::sNumFastCacheReads = 0;
LLViewerTextureList gTextureList;
static LLTrace::BlockTimerStatHandle FTM_PROCESS_IMAGES("Process Images");
ETexListType get_element_type(S32 priority)
{
    return (priority == LLViewerFetchedTexture::BOOST_ICON) ? TEX_LIST_SCALE : TEX_LIST_STANDARD;
}
LLTextureKey::LLTextureKey()
: textureId(LLUUID::null),
textureType(TEX_LIST_STANDARD)
{
}
LLTextureKey::LLTextureKey(LLUUID id, ETexListType tex_type)
: textureId(id), textureType(tex_type)
{
}
LLViewerTextureList::LLViewerTextureList()
	: mForceResetTextureStats(FALSE),
	mUpdateStats(FALSE),
	mMaxResidentTexMemInMegaBytes(0),
	mMaxTotalTextureMemInMegaBytes(0),
	mInitialized(FALSE)
{
}
void LLViewerTextureList::init()
{
	mInitialized = TRUE ;
	sNumImages = 0;
	mUpdateStats = TRUE;
	mMaxResidentTexMemInMegaBytes = (U32Bytes)0;
	mMaxTotalTextureMemInMegaBytes = (U32Bytes)0;
	if (gNoRender)
	{
		return;
	}
	updateMaxResidentTexMem(S32Megabytes(0));
	doPreloadImages();
}
void LLViewerTextureList::doPreloadImages()
{
	LL_DEBUGS("ViewerImages") << "Preloading images..." << LL_ENDL;
	llassert_always(mInitialized) ;
	llassert_always(mImageList.empty()) ;
	llassert_always(mUUIDMap.empty()) ;
	llassert_always(mUUIDDict.empty());
	LLViewerFetchedTexture::sMissingAssetImagep = LLViewerTextureManager::getFetchedTextureFromFile("missing_asset.tga", FTT_LOCAL_FILE, MIPMAP_NO, LLViewerFetchedTexture::BOOST_UI);
	LLViewerFetchedTexture::sWhiteImagep = LLViewerTextureManager::getFetchedTextureFromFile("white.tga", FTT_LOCAL_FILE, MIPMAP_NO, LLViewerFetchedTexture::BOOST_UI);
	LLTexUnit::sWhiteTexture = LLViewerFetchedTexture::sWhiteImagep->getTexName();
	LLUIImageList* image_list = LLUIImageList::getInstance();
	LLViewerFetchedTexture::sFlatNormalImagep = LLViewerTextureManager::getFetchedTextureFromFile("flatnormal.tga", FTT_LOCAL_FILE, MIPMAP_NO, LLViewerFetchedTexture::BOOST_BUMP);
	image_list->initFromFile();
	LLViewerTextureManager::getFetchedTexture(IMG_SHOT);
	LLViewerTextureManager::getFetchedTexture(IMG_SMOKE_POOF);
	LLViewerFetchedTexture* image = LLViewerTextureManager::getFetchedTextureFromFile("silhouette.j2c", FTT_LOCAL_FILE, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI);
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	image = LLViewerTextureManager::getFetchedTextureFromFile("world/NoEntryLines.png", FTT_LOCAL_FILE, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI);
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	image = LLViewerTextureManager::getFetchedTextureFromFile("world/NoEntryPassLines.png", FTT_LOCAL_FILE, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI);
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	image = LLViewerTextureManager::getFetchedTexture(DEFAULT_WATER_NORMAL, FTT_DEFAULT, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI);
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	image = LLViewerTextureManager::getFetchedTextureFromFile("transparent.j2c", FTT_LOCAL_FILE, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI, LLViewerTexture::FETCHED_TEXTURE,
		0,0,LLUUID("8dcd4a48-2d37-4909-9f78-f7a9eb4ef903"));
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	image = LLViewerTextureManager::getFetchedTextureFromFile("transparent.j2c", FTT_LOCAL_FILE, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI, LLViewerTexture::FETCHED_TEXTURE,
		0,0,LLUUID("e97cf410-8e61-7005-ec06-629eba4cd1fb"));
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	image = LLViewerTextureManager::getFetchedTextureFromFile("transparent.j2c", FTT_LOCAL_FILE, MIPMAP_YES, LLViewerFetchedTexture::BOOST_UI, LLViewerTexture::FETCHED_TEXTURE,
		0,0,LLUUID("38b86f85-2575-52a9-a531-23108d8da837"));
	if (image)
	{
		image->setAddressMode(LLTexUnit::TAM_WRAP);
		mImagePreloads.insert(image);
	}
	{
		LLPointer<LLUIImage> temp_image = image_list->getUIImage("checkerboard.tga", LLViewerFetchedTexture::BOOST_UI);
		if(temp_image.notNull() && temp_image->getImage().notNull())
		{
			LLViewerTexture *tex = (LLViewerTexture*)temp_image->getImage().get();
			tex->setAddressMode(LLTexUnit::TAM_WRAP);
			tex->setFilteringOption(LLTexUnit::TFO_POINT);
		}
	}
}
static std::string get_texture_list_name()
{
	return gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "texture_list_" + gSavedSettings.getString("LoginLocation") + ".xml");
}
void LLViewerTextureList::doPrefetchImages()
{
	if (LLAppViewer::instance()->getPurgeCache())
	{
		return;
	}
	LLSD imagelist;
	std::string filename = get_texture_list_name();
	llifstream file;
	file.open(filename.c_str());
	if (file.is_open())
	{
		if ( ! LLSDSerialize::fromXML(imagelist, file) )
        {
            file.close();
            LL_WARNS() << "XML parse error reading texture list '" << filename << "'" << LL_ENDL;
            LL_WARNS() << "Removing invalid texture list '" << filename << "'" << LL_ENDL;
            LLFile::remove(filename);
            return;
        }
        file.close();
	}
    S32 texture_count = 0;
	for (LLSD::array_iterator iter = imagelist.beginArray();
		 iter != imagelist.endArray(); ++iter)
	{
		LLSD imagesd = *iter;
		LLUUID uuid = imagesd["uuid"];
		S32 pixel_area = imagesd["area"];
		S32 texture_type = imagesd["type"];
		if(LLViewerTexture::FETCHED_TEXTURE == texture_type || LLViewerTexture::LOD_TEXTURE == texture_type)
		{
			LLViewerFetchedTexture* image = LLViewerTextureManager::getFetchedTexture(uuid, FTT_DEFAULT, MIPMAP_TRUE, LLGLTexture::BOOST_NONE, texture_type);
			if (image)
			{
                texture_count += 1;
				image->addTextureStats((F32)pixel_area);
			}
		}
	}
    LL_DEBUGS() << "fetched " << texture_count << " images from " << filename << LL_ENDL;
}
LLViewerTextureList::~LLViewerTextureList()
{
}
void LLViewerTextureList::shutdown()
{
	mFastCacheList.clear();
	mImagePreloads.clear();
	typedef std::set<std::pair<S32,LLViewerFetchedTexture*> > image_area_list_t;
	image_area_list_t image_area_list;
	for (image_priority_list_t::iterator iter = mImageList.begin();
		 iter != mImageList.end(); ++iter)
	{
		LLViewerFetchedTexture* image = *iter;
		if (!(image->getType() == LLViewerTexture::FETCHED_TEXTURE || image->getType() == LLViewerTexture::LOD_TEXTURE) ||
			image->getFTType() != FTT_DEFAULT ||
			image->getID() == IMG_DEFAULT)
		{
			continue;
		}
		if (!image->hasGLTexture() ||
			!image->getUseDiscard() ||
			image->needsAux()
			)
		{
			continue;
		}
		if(!image->getBoundRecently())
		{
			continue ;
		}
		S32 desired = image->getDesiredDiscardLevel();
		if (desired >= 0 && desired < MAX_DISCARD_LEVEL)
		{
			S32 pixel_area = image->getWidth(desired) * image->getHeight(desired);
			image_area_list.insert(std::make_pair(pixel_area, image));
		}
	}
	LLSD imagelist;
	const S32 max_count = 1000;
	S32 count = 0;
	S32 image_type ;
	for (image_area_list_t::reverse_iterator riter = image_area_list.rbegin();
		 riter != image_area_list.rend(); ++riter)
	{
		LLViewerFetchedTexture* image = riter->second;
		image_type = (S32)image->getType() ;
		imagelist[count]["area"] = riter->first;
		imagelist[count]["uuid"] = image->getID();
		imagelist[count]["type"] = image_type;
		if (++count >= max_count)
			break;
	}
	if (count > 0 && !gDirUtilp->getLindenUserDir(true).empty())
	{
		std::string filename = get_texture_list_name();
		llofstream file;
		file.open(filename);
		LLSDSerialize::toPrettyXML(imagelist, file);
	}
	mCallbackList.clear();
	mLoadingStreamList.clear();
	mCreateTextureList.clear();
	mUUIDMap.clear();
	mUUIDDict.clear();
	mImageList.clear();
	mInitialized = FALSE ;
}
void LLViewerTextureList::dump()
{
	LL_INFOS() << "LLViewerTextureList::dump()" << LL_ENDL;
	for (image_priority_list_t::iterator it = mImageList.begin(); it != mImageList.end(); ++it)
	{
		LLViewerFetchedTexture* image = *it;
		LL_INFOS() << "priority " << image->getDecodePriority()
		<< " boost " << image->getBoostLevel()
		<< " size " << image->getWidth() << "x" << image->getHeight()
		<< " discard " << image->getDiscardLevel()
		<< " desired " << image->getDesiredDiscardLevel()
		<< " http://asset.siva.lindenlab.com/" << image->getID() << ".texture"
		<< LL_ENDL;
	}
}
void LLViewerTextureList::destroyGL(BOOL save_state)
{
	clearFetchingRequests();
	LLImageGL::destroyGL(save_state);
}
void LLViewerTextureList::restoreGL()
{
	llassert_always(mInitialized) ;
	LLImageGL::restoreGL();
}
LLViewerFetchedTexture* LLViewerTextureList::getImageFromFile(const std::string& filename,
												   FTType f_type,
												   BOOL usemipmaps,
												   LLViewerTexture::EBoostLevel boost_priority,
												   S8 texture_type,
												   LLGLint internal_format,
												   LLGLenum primary_format,
												   const LLUUID& force_id)
{
	if(!mInitialized)
	{
		return NULL ;
	}
	bool full = filename.size() >
#ifdef LL_WINDOWS
	3 && filename.substr(1, 2) == ":\\";
#else
	1 && filename.front() == '/';
#endif
	std::string full_path = full ? filename : gDirUtilp->findSkinnedFilename("textures", filename);
	if (full_path.empty() || (full && !gDirUtilp->fileExists(full_path)))
	{
		LL_WARNS() << "Failed to find local image file: " << filename << LL_ENDL;
		LLViewerTexture::EBoostLevel priority = LLGLTexture::BOOST_UI;
		return LLViewerTextureManager::getFetchedTexture(IMG_DEFAULT, FTT_DEFAULT, TRUE, priority);
	}
	std::string url = "file://" + full_path;
	return getImageFromUrl(url, f_type, usemipmaps, boost_priority, texture_type, internal_format, primary_format, force_id);
}
LLViewerFetchedTexture* LLViewerTextureList::getImageFromUrl(const std::string& url,
												   FTType f_type,
												   BOOL usemipmaps,
												   LLViewerTexture::EBoostLevel boost_priority,
												   S8 texture_type,
												   LLGLint internal_format,
												   LLGLenum primary_format,
												   const LLUUID& force_id)
{
	if(!mInitialized)
	{
		return NULL ;
	}
	if (gNoRender)
	{
		return LLViewerTextureManager::getFetchedTexture(IMG_DEFAULT, FTT_DEFAULT, TRUE, LLGLTexture::BOOST_UI);
	}
	LLUUID new_id;
	if (force_id.notNull())
	{
		new_id = force_id;
	}
	else
	{
		new_id.generate(url);
	}
	LLPointer<LLViewerFetchedTexture> imagep = findImage(new_id, get_element_type(boost_priority));
	if (!imagep.isNull())
	{
		LLViewerFetchedTexture *texture = imagep.get();
		if (texture->getUrl().empty())
		{
			LL_WARNS() << "Requested texture " << new_id << " already exists but does not have a URL" << LL_ENDL;
		}
		else if (texture->getUrl() != url)
		{
			LL_DEBUGS("Avatar") << "Requested texture " << new_id
								<< " already exists with a different url, requested: " << url
								<< " current: " << texture->getUrl() << LL_ENDL;
		}
	}
	if (imagep.isNull())
	{
		switch(texture_type)
		{
		case LLViewerTexture::FETCHED_TEXTURE:
			imagep = new LLViewerFetchedTexture(url, f_type, new_id, usemipmaps);
			break ;
		case LLViewerTexture::LOD_TEXTURE:
			imagep = new LLViewerLODTexture(url, f_type, new_id, usemipmaps);
			break ;
		default:
			LL_ERRS() << "Invalid texture type " << texture_type << LL_ENDL ;
		}
		if (internal_format && primary_format)
		{
			imagep->setExplicitFormat(internal_format, primary_format);
		}
		addImage(imagep, get_element_type(boost_priority));
		if (boost_priority != 0)
		{
			if (boost_priority == LLViewerFetchedTexture::BOOST_UI)
			{
				imagep->dontDiscard();
			}
			if (boost_priority == LLViewerFetchedTexture::BOOST_ICON)
			{
				imagep->dontDiscard();
				imagep->forceActive();
			}
			imagep->setBoostLevel(boost_priority);
		}
		maybeAddToFastCache(imagep, boost_priority);
	}
	imagep->setGLTextureCreated(true);
	return imagep;
}
LLViewerFetchedTexture* LLViewerTextureList::getImage(const LLUUID &image_id,
												   FTType f_type,
												   BOOL usemipmaps,
												   LLViewerTexture::EBoostLevel boost_priority,
												   S8 texture_type,
												   LLGLint internal_format,
												   LLGLenum primary_format,
												   LLHost request_from_host)
{
	if(!mInitialized)
	{
		return NULL ;
	}
	if ((&image_id == NULL) || image_id.isNull())
	{
		return (LLViewerTextureManager::getFetchedTexture(IMG_DEFAULT, FTT_DEFAULT, TRUE, LLGLTexture::BOOST_UI));
	}
	LLPointer<LLViewerFetchedTexture> imagep = findImage(image_id, get_element_type(boost_priority));
	if (!imagep.isNull())
	{
		if (boost_priority != LLViewerTexture::BOOST_ALM && imagep->getBoostLevel() == LLViewerTexture::BOOST_ALM)
		{
			imagep->setBoostLevel(LLViewerTexture::BOOST_NONE);
		}
		LLViewerFetchedTexture *texture = imagep.get();
		if (request_from_host.isOk() &&
			!texture->getTargetHost().isOk())
		{
			LL_WARNS() << "Requested texture " << image_id << " already exists but does not have a host" << LL_ENDL;
		}
		else if (request_from_host.isOk() &&
				 texture->getTargetHost().isOk() &&
				 request_from_host != texture->getTargetHost())
		{
			LL_WARNS() << "Requested texture " << image_id << " already exists with a different target host, requested: "
					<< request_from_host << " current: " << texture->getTargetHost() << LL_ENDL;
		}
		if (f_type != FTT_DEFAULT && imagep->getFTType() != f_type)
		{
			LL_WARNS() << "FTType mismatch: requested " << f_type << " image has " << imagep->getFTType() << LL_ENDL;
		}
	}
	if (imagep.isNull())
	{
		imagep = createImage(image_id, f_type, usemipmaps, boost_priority, texture_type, internal_format, primary_format, request_from_host) ;
	}
	imagep->setGLTextureCreated(true);
	return imagep;
}
LLViewerFetchedTexture* LLViewerTextureList::createImage(const LLUUID &image_id,
												   FTType f_type,
												   BOOL usemipmaps,
												   LLViewerTexture::EBoostLevel boost_priority,
												   S8 texture_type,
												   LLGLint internal_format,
												   LLGLenum primary_format,
												   LLHost request_from_host)
{
	LLPointer<LLViewerFetchedTexture> imagep ;
	switch(texture_type)
	{
	case LLViewerTexture::FETCHED_TEXTURE:
		imagep = new LLViewerFetchedTexture(image_id, f_type, request_from_host, usemipmaps);
		break ;
	case LLViewerTexture::LOD_TEXTURE:
		imagep = new LLViewerLODTexture(image_id, f_type, request_from_host, usemipmaps);
		break ;
	default:
		LL_ERRS() << "Invalid texture type " << texture_type << LL_ENDL ;
	}
	if (internal_format && primary_format)
	{
		imagep->setExplicitFormat(internal_format, primary_format);
	}
	addImage(imagep, get_element_type(boost_priority));
	if (boost_priority != 0)
	{
		if (boost_priority == LLViewerFetchedTexture::BOOST_UI)
		{
			imagep->dontDiscard();
		}
		if (boost_priority == LLViewerFetchedTexture::BOOST_ICON)
		{
			imagep->dontDiscard();
			imagep->forceActive();
		}
		imagep->setBoostLevel(boost_priority);
	}
	else
	{
		imagep->forceActive() ;
	}
	maybeAddToFastCache(imagep, boost_priority);
	return imagep ;
}
void LLViewerTextureList::maybeAddToFastCache(LLViewerFetchedTexture* imagep, LLViewerTexture::EBoostLevel boost_priority)
{
	static LLCachedControl<bool> fast_cache_fetching_enabled(gSavedSettings, "FastCacheFetchEnabled", true);
	if (!fast_cache_fetching_enabled || !imagep)
	{
		return;
	}
	if (boost_priority == LLViewerFetchedTexture::BOOST_SCULPTED
		|| boost_priority == LLViewerFetchedTexture::BOOST_UI
		|| boost_priority == LLViewerFetchedTexture::BOOST_ICON
		|| imagep->getFTType() == FTT_LOCAL_FILE)
	{
		return;
	}
	const std::string& url = imagep->getUrl();
	if (url.compare(0, 7, "file://") == 0)
	{
		return;
	}
	mFastCacheList.insert(imagep);
	imagep->setInFastCacheList(true);
}
void LLViewerTextureList::findTexturesByID(const LLUUID &image_id, std::vector<LLViewerFetchedTexture*> &output)
{
    LLTextureKey search_key(image_id, TEX_LIST_STANDARD);
    uuid_map_t::iterator iter = mUUIDMap.lower_bound(search_key);
    while (iter != mUUIDMap.end() && iter->first.textureId == image_id)
    {
        output.push_back(iter->second);
        iter++;
    }
}
LLViewerFetchedTexture *LLViewerTextureList::findImage(const LLTextureKey &search_key)
{
	const auto& iter = mUUIDDict.find(search_key);
	if(iter == mUUIDDict.end())
		return NULL;
    return iter->second;
}
LLViewerFetchedTexture *LLViewerTextureList::findImage(const LLUUID &image_id, ETexListType tex_type)
{
    return findImage(LLTextureKey(image_id, tex_type));
}
void LLViewerTextureList::addImageToList(LLViewerFetchedTexture *image)
{
	assert_main_thread();
	llassert_always(mInitialized) ;
	llassert(image);
	if (image->isInImageList())
	{
		LL_WARNS() << "LLViewerTextureList::addImageToList - image " << image->getID()  << " already in list" << LL_ENDL;
	}
	else
	{
		if((mImageList.insert(image)).second != true)
		{
				LL_WARNS() << "Error happens when insert image " << image->getID()  << " into mImageList!" << LL_ENDL ;
		}
		image->setInImageList(TRUE) ;
	}
}
void LLViewerTextureList::removeImageFromList(LLViewerFetchedTexture *image)
{
	assert_main_thread();
	llassert_always(mInitialized) ;
	llassert(image);
	S32 count = 0;
	if (image->isInImageList())
	{
		count = mImageList.erase(image) ;
		if(count != 1)
	{
			LL_INFOS() << "Image  " << image->getID()
				<< " had mInImageList set but mImageList.erase() returned " << count
				<< LL_ENDL;
		}
	}
	else
	{
		LL_INFOS() << "Calling removeImageFromList() for " << image->getID()
			<< " but doesn't have mInImageList set"
			<< " ref count is " << image->getNumRefs()
			<< LL_ENDL;
		const auto& iter = mUUIDDict.find(LLTextureKey(image->getID(), (ETexListType)image->getTextureListType()));
		if(iter == mUUIDDict.end())
		{
			LL_INFOS() << "Image  " << image->getID() << " is also not in mUUIDMap!" << LL_ENDL ;
		}
		else if (iter->second != image)
		{
			LL_INFOS() << "Image  " << image->getID() << " was in mUUIDMap but with different pointer" << LL_ENDL ;
	}
		else
	{
			LL_INFOS() << "Image  " << image->getID() << " was in mUUIDMap with same pointer" << LL_ENDL ;
		}
		count = mImageList.erase(image) ;
		if(count != 0)
		{
			LL_WARNS() << "Image  " << image->getID()
				<< " had mInImageList false but mImageList.erase() returned " << count
				<< LL_ENDL;
		}
	}
	image->setInImageList(FALSE) ;
}
void LLViewerTextureList::addImage(LLViewerFetchedTexture *new_image, ETexListType tex_type)
{
	if (!new_image)
	{
		LL_WARNS() << "No image to add to image list" << LL_ENDL;
		return;
	}
	LLUUID image_id = new_image->getID();
	LLTextureKey key(image_id, tex_type);
	LLViewerFetchedTexture *image = findImage(key);
	if (image)
	{
		LL_INFOS() << "Image with ID " << image_id << " already in list" << LL_ENDL;
	}
	sNumImages++;
	addImageToList(new_image);
	auto ret_pair = mUUIDMap.emplace(key, new_image);
	if (!ret_pair.second)
	{
		ret_pair.first->second = new_image;
	}
	mUUIDDict.insert_or_assign(key, new_image);
	new_image->setTextureListType(tex_type);
}
void LLViewerTextureList::releaseIfCacheOnly(const LLUUID& image_id)
{
	if (!mInitialized || image_id.isNull() || image_id == IMG_DEFAULT || image_id == IMG_DEFAULT_AVATAR || image_id == IMG_INVISIBLE)
	{
		return;
	}
	LLPointer<LLViewerFetchedTexture> image = findImage(image_id, TEX_LIST_STANDARD);
	if (!image || image->getNumRefs() != 3 || image->getTotalNumFaces() != 0 || image->hasCallbacks() || image->hasFetcher() || image->hasParcelMedia() || image->isDeleted())
	{
		return;
	}
	for (U32 channel = 0; channel < LLRender::NUM_VOLUME_TEXTURE_CHANNELS; ++channel)
	{
		if (image->getNumVolumes(channel) > 0)
		{
			return;
		}
	}
	deleteImage(image.get());
}
void LLViewerTextureList::deleteImage(LLViewerFetchedTexture *image)
{
	if( image)
	{
		if (image->hasCallbacks())
		{
			mCallbackList.erase(image);
		}
		const LLTextureKey key(image->getID(), (ETexListType)image->getTextureListType());
		llverify(mUUIDMap.erase(key) == 1);
		llverify(mUUIDDict.erase(key) == 1);
		sNumImages--;
		removeImageFromList(image);
	}
}
void LLViewerTextureList::dirtyImage(LLViewerFetchedTexture *image)
{
	mDirtyTextureList.insert(image);
}
static LLTrace::BlockTimerStatHandle FTM_IMAGE_MARK_DIRTY("Dirty Images");
static LLTrace::BlockTimerStatHandle FTM_IMAGE_UPDATE_PRIORITIES("Prioritize");
static LLTrace::BlockTimerStatHandle FTM_IMAGE_CALLBACKS("Callbacks");
static LLTrace::BlockTimerStatHandle FTM_IMAGE_FETCH("Fetch");
static LLTrace::BlockTimerStatHandle FTM_IMAGE_CREATE("Create");
static LLTrace::BlockTimerStatHandle FTM_IMAGE_STATS("Stats");
static LLTrace::BlockTimerStatHandle FTM_IMAGE_MEDIA("Media");
static void allynUpdateLoadGovernor()
{
	static LLCachedControl<F32> target_fps(gSavedSettings, "AllynLoadTargetFps", 30.f);
	static LLCachedControl<F32> bg_scale(gSavedSettings, "AllynBackgroundLoadScale", 0.4f);
	static LLCachedControl<S32> http_max(gSavedSettings, "AllynTextureHttpMax", 12);
	static LLCachedControl<S32> raw_mb(gSavedSettings, "AllynRawMemoryMB", 512);
	static LLCachedControl<F32> bg_min_scale(gSavedSettings, "AllynBackgroundMinScale", 0.1f);
	static F32 smooth_ms = 16.f;
	static F32 scale = 1.f;
	static F32 mem_smooth = 1.f;
	static F32 mem_sample_at = -1.f;
	const F32 work_ms = AllynLoad::work_ms();
	smooth_ms += (work_ms - smooth_ms) * 0.1f;
	const F32 target_ms = 1000.f / llmax(target_fps.get(), 5.f);
	if (smooth_ms > target_ms * 1.25f)      scale -= scale * 1.2f * (1.f/60.f);
	else if (smooth_ms < target_ms * 0.85f) scale += 0.25f * (1.f/60.f);
	scale = llclamp(scale, 0.15f, 1.f);
	if (mem_sample_at < 0.f || (gFrameTimeSeconds - mem_sample_at) >= 1.f)
	{
		mem_sample_at = gFrameTimeSeconds;
		const F32 mem_now = LLMemory::getMemoryPressureScale();
		mem_smooth += (mem_now - mem_smooth) * 0.35f;
		mem_smooth = llclamp(mem_smooth, 0.08f, 1.f);
	}
	const int instances = llmax(1, LLMemory::getActiveInstanceCount());
	const bool focused = gFocusMgr.getAppHasFocus();
	const bool starting = LLStartUp::getStartupState() < STATE_STARTED;
	const bool mem_critical = mem_smooth <= 0.2f;
	LLViewerRegion* region = gAgent.getRegion();
	static U64 last_region_handle = 0;
	static F32 grace_until = 0.f;
	if (region && region->getHandle() != last_region_handle)
	{
		last_region_handle = region->getHandle();
		grace_until = gFrameTimeSeconds + 60.f;
	}
	static bool was_focused = true;
	if (focused && !was_focused)
	{
		scale = 1.f;
		grace_until = llmax(grace_until, (F32)gFrameTimeSeconds + 3.f);
	}
	was_focused = focused;
	const bool grace = (starting || (gFrameTimeSeconds < grace_until)) && !mem_critical;
	AllynLoad::set_grace_until(grace_until);
	AllynLoad::State& st = AllynLoad::state();
	st.focused = focused;
	st.mem_scale = mem_smooth;
	const F32 mem_factor = mem_critical
		? mem_smooth
		: (focused ? llmax(mem_smooth, 0.5f) : llmax(mem_smooth, 0.3f));
	F32 load_scale = 1.f;
	if (grace)
	{
		load_scale = 1.f;
	}
	else if (focused)
	{
		load_scale = scale;
	}
	else
	{
		F32 bg = llclamp(bg_scale.get(), bg_min_scale.get(), 1.f);
		if (instances > 1)
		{
			bg = llmin(bg, 1.f / (F32)instances);
		}
		load_scale = llmin(scale, bg);
	}
	load_scale *= mem_factor;
	if (instances > 1 && !focused)
	{
		load_scale *= llclamp(1.f / sqrtf((F32)instances), 0.35f, 1.f);
	}
	const F32 scale_floor = mem_critical ? 0.1f : (focused ? 0.35f : 0.15f);
	st.scale = llclamp(load_scale, scale_floor, 1.f);
	const S32 http_share = llmax(focused ? 8 : 4, http_max.get() / llmax(1, instances));
	const F32 http_factor = mem_critical ? mem_factor : llmax(mem_factor, 0.65f);
	st.http_max = llmax(mem_critical ? 2 : (focused ? 6 : 3), (S32)(http_share * http_factor + 0.5f));
	S32 raw_share = llmax(80, raw_mb.get() / instances);
#if LL_WINDOWS
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (GlobalMemoryStatusEx(&memstat) && memstat.ullTotalPhys > 0)
	{
		const U64 fair_mb = (memstat.ullTotalPhys * 3ULL / 4ULL) / (U64)instances / (1024ULL * 1024ULL);
		const S32 raw_cap = (S32)llmax((U64)80, fair_mb / 6ULL);
		raw_share = llmin(raw_share, raw_cap);
	}
#endif
	const S32 raw_floor = mem_critical ? 48 : (focused ? 96 : 64);
	const S64 cached_reserve = (S64)llmax(0, LLImageRaw::sRawImageCachedCount) * 16384;
	st.raw_limit = (S64)llmax(raw_floor, (S32)(raw_share * mem_factor)) * 1024 * 1024 + cached_reserve;
}
static void allynLogTextureMemory(S32 create_pending, S32 image_count)
{
	static LLTimer log_timer;
	static bool logged_once = false;
	if (logged_once && log_timer.getElapsedTimeF32() < 120.f)
	{
		return;
	}
	if (LLStartUp::getStartupState() < STATE_STARTED)
	{
		return;
	}
	logged_once = true;
	log_timer.reset();
	const S64 raw_now = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
	const S64 raw_limit = AllynLoad::state().raw_limit.load();
	S32 requests = 0;
	U32 decodes = 0;
	U32 refined = 0;
	U32 repeated = 0;
	LLTextureFetch* fetch = LLAppViewer::getTextureFetch();
	if (fetch)
	{
		requests = fetch->getNumRequests();
		decodes = fetch->getDecodeStartedCount();
		refined = fetch->getRefineDecodedCount();
		repeated = fetch->getSameLevelDecodeCount();
	}
	LL_WARNS("Texture") << "Allyn texture memory:"
		<< " raw " << (raw_now >> 20) << "/" << (raw_limit >> 20) << "MB"
		<< " raw_images " << LLImageRaw::sRawImageCount
		<< " cached " << LLImageRaw::sRawImageCachedCount
		<< " formatted " << (S32)BYTES_TO_MEGA_BYTES(LLImageFormatted::sGlobalFormattedMemory) << "MB"
		<< " gl " << (S32)LLImageGL::sGlobalTextureMemory.valueInUnits<LLUnits::Megabytes>()
		<< "/" << gTextureList.getMaxTotalTextureMem().value() << "MB"
		<< " bound " << (S32)LLImageGL::sBoundTextureMemory.valueInUnits<LLUnits::Megabytes>()
		<< "/" << gTextureList.getMaxResidentTexMem().value() << "MB"
		<< " bias " << LLViewerTexture::sDesiredDiscardBias
		<< " images " << image_count
		<< " create " << create_pending
		<< " requests " << requests
		<< " decodes " << decodes
		<< " refined " << refined
		<< " repeated " << repeated
		<< " private " << (S32)(LLMemory::getSelfCommitPrivate() >> 20) << "MB"
		<< " ws " << (S32)(LLMemory::getSelfWorkingSet() >> 20) << "MB"
		<< " pressure " << AllynLoad::mem_scale()
		<< " instances " << LLMemory::getActiveInstanceCount()
		<< LL_ENDL;
}

void LLViewerTextureList::updateImages(F32 max_time)
{
	if(gTeleportDisplay && gAgent.getTeleportState() != LLAgent::TELEPORT_ARRIVING)
	{
		return;
	}
	allynUpdateLoadGovernor();
	const F32 unscaled_max_time = max_time;
	max_time *= llclamp(AllynLoad::scale(), 0.2f, 1.f);
	S64 global_raw_memory;
	{
		global_raw_memory = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
	}
	LLViewerStats::getInstance()->mNumImagesStat.addValue(sNumImages);
	LLViewerStats::getInstance()->mNumRawImagesStat.addValue(LLImageRaw::sRawImageCount);
	LLViewerStats::getInstance()->mGLTexMemStat.addValue((F32)LLImageGL::sGlobalTextureMemory.valueInUnits<LLUnits::Megabytes>());
	LLViewerStats::getInstance()->mGLBoundMemStat.addValue((F32)LLImageGL::sBoundTextureMemory.valueInUnits<LLUnits::Megabytes>());
	LLViewerStats::getInstance()->mRawMemStat.addValue((F32)BYTES_TO_MEGA_BYTES(global_raw_memory));
	LLViewerStats::getInstance()->mFormattedMemStat.addValue((F32)BYTES_TO_MEGA_BYTES(LLImageFormatted::sGlobalFormattedMemory));
	{
		LL_RECORD_BLOCK_TIME(FTM_IMAGE_UPDATE_PRIORITIES);
		updateImagesDecodePriorities();
	}
	F32 total_max_time = max_time;
	{
		max_time -= updateImagesLoadingFastCache(max_time);
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_IMAGE_FETCH);
		max_time -= updateImagesFetchTextures(max_time);
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_IMAGE_CREATE);
		F32 create_budget = llmax(max_time, total_max_time * .50f);
		create_budget = llmax(create_budget, unscaled_max_time * .45f);
		global_raw_memory = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
		const S64 raw_limit_pre = AllynLoad::state().raw_limit.load();
		if (!mCreateTextureList.empty())
		{
			F32 min_create = AllynLoad::focused() ? 0.008f : 0.004f;
			if (global_raw_memory > raw_limit_pre)
			{
				min_create = AllynLoad::focused() ? 0.02f : 0.01f;
			}
			create_budget = llmax(create_budget, min_create);
		}
		max_time = create_budget;
		max_time -= updateImagesCreateTextures(max_time);
	}
	{
		global_raw_memory = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
		const S64 raw_limit = AllynLoad::state().raw_limit.load();
		const bool over_soft = global_raw_memory > raw_limit + (raw_limit / 4);
		const bool over_hard = global_raw_memory > raw_limit + raw_limit / 2;
		if (over_soft || over_hard)
		{
			if (over_hard && !mCreateTextureList.empty())
			{
				updateImagesCreateTextures(AllynLoad::focused() ? 0.08f : 0.04f);
			}
			S32 purged = 0;
			const S32 purge_cap = over_hard ? 256 : 48;
			for (image_priority_list_t::iterator iter = mImageList.begin();
				iter != mImageList.end() && purged < purge_cap; ++iter)
			{
				LLViewerFetchedTexture* image = *iter;
				if (!image)
				{
					continue;
				}
				if (mCreateTextureList.find(image) != mCreateTextureList.end())
				{
					continue;
				}
				if (image->getRawImage() == NULL)
				{
					continue;
				}
				if (!over_hard)
				{
					if (!image->hasGLTexture())
					{
						continue;
					}
					if (image->getDiscardLevel() > image->getDesiredDiscardLevel())
					{
						continue;
					}
					image->destroyRawImage();
				}
				else if (image->hasGLTexture())
				{
					image->allynReleaseRawMemory();
				}
				else
				{
					continue;
				}
				++purged;
				if (over_hard && (*AIAccess<S64>(LLImageRaw::sGlobalRawMemory)) <= raw_limit)
				{
					break;
				}
			}
		}
	}
	allynLogTextureMemory((S32)mCreateTextureList.size(), sNumImages);
	if (!mDirtyTextureList.empty())
	{
		LL_RECORD_BLOCK_TIME(FTM_IMAGE_MARK_DIRTY);
		gPipeline.dirtyPoolObjectTextures(mDirtyTextureList);
		mDirtyTextureList.clear();
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_IMAGE_CALLBACKS);
		bool didone = false;
		for (image_list_t::iterator iter = mCallbackList.begin();
			iter != mCallbackList.end(); )
		{
			LLViewerFetchedTexture* image = *iter++;
			if (!image->getUrl().empty())
			{
				didone = image->doLoadedCallbacks();
			}
			else if (!didone)
			{
				didone = image->doLoadedCallbacks();
			}
		}
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_IMAGE_STATS);
		updateImagesUpdateStats();
	}
}
void LLViewerTextureList::clearFetchingRequests()
{
	if (LLAppViewer::getTextureFetch()->getNumRequests() == 0)
	{
		return;
	}
	LLAppViewer::getTextureFetch()->deleteAllRequests();
	for (image_priority_list_t::iterator iter = mImageList.begin();
		 iter != mImageList.end(); ++iter)
	{
		LLViewerFetchedTexture* imagep = *iter;
		imagep->forceToDeleteRequest() ;
	}
}
void LLViewerTextureList::updateImagesDecodePriorities()
{
	{
		F32 lazy_flush_timeout = 30.f;
		F32 max_inactive_time  = 20.f;
		S32 min_refs = 3;
		bool reset_timer = gViewerWindow->getProgressView()->getVisible();
        static const S32 MAX_PRIO_UPDATES = gSavedSettings.getS32("TextureFetchUpdatePriorities");
		const size_t max_update_count = llmin((S32) (MAX_PRIO_UPDATES*MAX_PRIO_UPDATES*gFrameIntervalSeconds) + 1, MAX_PRIO_UPDATES);
		S32 update_counter = llmin(max_update_count, mUUIDMap.size());
		uuid_map_t::iterator iter = mUUIDMap.upper_bound(mLastUpdateKey);
		while ((update_counter-- > 0) && !mUUIDMap.empty())
		{
			if (iter == mUUIDMap.end())
			{
				iter = mUUIDMap.begin();
			}
            mLastUpdateKey = iter->first;
			LLPointer<LLViewerFetchedTexture> imagep = iter->second;
			++iter;
			S32 num_refs = imagep->getNumRefs();
			if (num_refs == min_refs)
			{
				if(reset_timer)
				{
					imagep->getLastReferencedTimer()->reset();
				}
				else if (imagep->getLastReferencedTimer()->getElapsedTimeF32() > lazy_flush_timeout)
				{
					deleteImage(imagep);
					imagep = NULL;
				}
				continue;
			}
			else
			{
				if(imagep->hasSavedRawImage())
				{
					if(imagep->getElapsedLastReferencedSavedRawImageTime() > max_inactive_time)
					{
						imagep->destroySavedRawImage() ;
					}
				}
				if(imagep->isDeleted())
				{
					continue ;
				}
				else if(imagep->isDeletionCandidate())
				{
					imagep->destroyTexture() ;
					continue ;
				}
				else if(imagep->isInactive())
				{
					if(reset_timer)
					{
						imagep->getLastReferencedTimer()->reset();
					}
					else if (imagep->getLastReferencedTimer()->getElapsedTimeF32() > max_inactive_time)
					{
						imagep->setDeletionCandidate() ;
					}
					continue ;
				}
				else
				{
					imagep->getLastReferencedTimer()->reset();
					imagep->setInactive() ;
				}
			}
			if (!imagep->isInImageList())
			{
				continue;
			}
			imagep->processTextureStats();
			F32 old_priority = imagep->getDecodePriority();
			F32 old_priority_test = llmax(old_priority, 0.0f);
			F32 decode_priority = imagep->calcDecodePriority();
			F32 decode_priority_test = llmax(decode_priority, 0.0f);
			if ((decode_priority_test < old_priority_test * .8f) ||
				(decode_priority_test > old_priority_test * 1.25f))
			{
				removeImageFromList(imagep);
				imagep->setDecodePriority(decode_priority);
				addImageToList(imagep);
			}
		}
	}
}
F32 LLViewerTextureList::updateImagesCreateTextures(F32 max_time)
{
	if (gNoRender || gGLManager.mIsDisabled) return 0.0f;
	LL_RECORD_BLOCK_TIME(FTM_IMAGE_CREATE);
	LLTimer create_timer;
	const F32 create_scale = AllynLoad::focused()
		? llmax(AllynLoad::scale(), 0.7f)
		: llmax(AllynLoad::scale(), 0.35f);
	S64 byte_cap = (S64)(1024.f * 1024.f + create_scale * 6.f * 1024.f * 1024.f);
	{
		const S64 raw_now = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
		const S64 raw_limit = AllynLoad::state().raw_limit.load();
		if (!mCreateTextureList.empty() && raw_now > raw_limit)
		{
			byte_cap = llmax(byte_cap, (S64)(12 * 1024 * 1024));
		}
	}
	S64 bytes = 0;
	S32 created = 0;
	image_list_t done;
	for (S32 pass = 0; pass < 2; ++pass)
	{
		for (image_list_t::iterator iter = mCreateTextureList.begin();
			 iter != mCreateTextureList.end(); ++iter)
		{
			LLViewerFetchedTexture *imagep = *iter;
			if (!imagep)
			{
				continue;
			}
			const bool hologram = imagep->getDiscardLevel() < 0;
			if ((pass == 0 && !hologram) || (pass == 1 && hologram))
			{
				continue;
			}
			if (done.find(imagep) != done.end())
			{
				continue;
			}
			const S64 raw_bytes = imagep->allynRawBytes();
			if (created > 0 && (bytes + raw_bytes > byte_cap || create_timer.getElapsedTimeF32() > max_time))
			{
				pass = 2;
				break;
			}
			if (!imagep->cancelStaleCreate())
			{
				imagep->createTexture();
			}
			bytes += raw_bytes;
			++created;
			done.insert(imagep);
		}
	}
	for (image_list_t::iterator iter = done.begin(); iter != done.end(); ++iter)
	{
		mCreateTextureList.erase(*iter);
	}
	return create_timer.getElapsedTimeF32();
}
F32 LLViewerTextureList::updateImagesLoadingFastCache(F32 max_time)
{
	if (gNoRender || gGLManager.mIsDisabled) return 0.0f;
	if (mFastCacheList.empty())
	{
		return 0.f;
	}
	LLTextureCache* cache = LLAppViewer::getTextureCache();
	if (!cache || !cache->getFastCacheMutex()->try_lock())
	{
		return 0.f;
	}
	LLTimer timer;
	image_list_t::iterator enditer = mFastCacheList.begin();
	for (image_list_t::iterator iter = mFastCacheList.begin();
		 iter != mFastCacheList.end();)
	{
		image_list_t::iterator curiter = iter++;
		enditer = iter;
		LLViewerFetchedTexture* imagep = *curiter;
		imagep->loadFromFastCache();
		++sNumFastCacheReads;
		if (timer.getElapsedTimeF32() > max_time)
		{
			break;
		}
	}
	cache->getFastCacheMutex()->unlock();
	mFastCacheList.erase(mFastCacheList.begin(), enditer);
	return timer.getElapsedTimeF32();
}
void LLViewerTextureList::clearImageDecodePriority(LLViewerFetchedTexture* imagep)
{
	if (!imagep)
	{
		return;
	}
	const BOOL was_listed = imagep->isInImageList();
	if (was_listed)
	{
		removeImageFromList(imagep);
	}
	imagep->setDecodePriority(-1.f);
	if (was_listed)
	{
		addImageToList(imagep);
	}
}
void LLViewerTextureList::forceImmediateUpdate(LLViewerFetchedTexture* imagep)
{
	if(!imagep)
	{
		return ;
	}
	if(imagep->isInImageList())
	{
		removeImageFromList(imagep);
	}
	imagep->processTextureStats();
	F32 decode_priority = LLViewerFetchedTexture::maxDecodePriority() ;
	imagep->setDecodePriority(decode_priority);
	addImageToList(imagep);
	return ;
}
F32 LLViewerTextureList::updateImagesFetchTextures(F32 max_time)
{
	LLTimer image_op_timer;
	static const S32 MAX_HIGH_PRIO_COUNT = gSavedSettings.getS32("TextureFetchUpdateHighPriority");
	static const S32 MAX_UPDATE_COUNT = gSavedSettings.getS32("TextureFetchUpdateMaxMediumPriority");
	static const S32 MIN_UPDATE_COUNT = gSavedSettings.getS32("TextureFetchUpdateMinMediumPriority");
	static const F32 MIN_PRIORITY_THRESHOLD = gSavedSettings.getF32("TextureFetchUpdatePriorityThreshold");
	static const bool SKIP_LOW_PRIO = gSavedSettings.getBOOL("TextureFetchUpdateSkipLowPriority");
	size_t max_priority_count = llmin((S32) (MAX_HIGH_PRIO_COUNT*MAX_HIGH_PRIO_COUNT*gFrameIntervalSeconds)+1, MAX_HIGH_PRIO_COUNT);
	const F32 allyn_scale = llmax(AllynLoad::scale(), AllynLoad::focused() ? 0.55f : 0.35f);
	max_priority_count = llmin(llmax((size_t)16, (size_t)(max_priority_count * allyn_scale)), mImageList.size());
	size_t total_update_count = mUUIDMap.size();
	size_t max_update_count = llmin((S32) (MAX_UPDATE_COUNT*MAX_UPDATE_COUNT*gFrameIntervalSeconds)+1, MAX_UPDATE_COUNT);
	max_update_count = llmin(llmax((size_t)32, (size_t)(max_update_count * allyn_scale)), total_update_count);
	typedef std::vector<LLViewerFetchedTexture*> entries_list_t;
	entries_list_t entries;
	size_t update_counter = max_priority_count;
	image_priority_list_t::iterator iter1 = mImageList.begin();
	while(update_counter > 0)
	{
		entries.push_back(*iter1);
		++iter1;
		update_counter--;
	}
	update_counter = max_update_count;
	if(update_counter > 0)
	{
		uuid_map_t::iterator iter2 = mUUIDMap.upper_bound(mLastFetchKey);
		while ((update_counter > 0) && (total_update_count > 0))
		{
			if (iter2 == mUUIDMap.end())
			{
				iter2 = mUUIDMap.begin();
			}
			LLViewerFetchedTexture* imagep = iter2->second;
            if (!SKIP_LOW_PRIO || (SKIP_LOW_PRIO && ((imagep->getDecodePriority() > MIN_PRIORITY_THRESHOLD) || imagep->hasFetcher())))
            {
                entries.push_back(imagep);
                update_counter--;
            }
			iter2++;
			total_update_count--;
		}
	}
	S32 fetch_count = 0;
	size_t min_update_count = llmin(llmax(8, (S32)(MIN_UPDATE_COUNT * allyn_scale)), (S32)(entries.size() - max_priority_count));
	S32 min_count = max_priority_count + min_update_count;
	for (entries_list_t::iterator iter3 = entries.begin();
		 iter3 != entries.end(); )
	{
		LLViewerFetchedTexture* imagep = *iter3++;
		fetch_count += (imagep->updateFetch() ? 1 : 0);
		if (min_count <= (S32)min_update_count)
		{
			mLastFetchKey = LLTextureKey(imagep->getID(), (ETexListType)imagep->getTextureListType());
		}
		if ((min_count-- <= 0) && (image_op_timer.getElapsedTimeF32() > max_time))
		{
			break;
		}
	}
	return image_op_timer.getElapsedTimeF32();
}
void LLViewerTextureList::updateImagesUpdateStats()
{
	if (mUpdateStats && mForceResetTextureStats)
	{
		for (image_priority_list_t::iterator iter = mImageList.begin();
			 iter != mImageList.end(); )
		{
			LLViewerFetchedTexture* imagep = *iter++;
			imagep->resetTextureStats();
		}
		mUpdateStats = FALSE;
		mForceResetTextureStats = FALSE;
	}
}
void LLViewerTextureList::decodeAllImages(F32 max_time)
{
	LLTimer timer;
	if(gNoRender) return;
	std::vector<LLPointer<LLViewerFetchedTexture> > image_list;
	for (image_priority_list_t::iterator iter = mImageList.begin();
		 iter != mImageList.end(); )
	{
		LLViewerFetchedTexture* imagep = *iter++;
		image_list.push_back(imagep);
		imagep->setInImageList(FALSE) ;
	}
	llassert_always(image_list.size() == mImageList.size()) ;
	mImageList.clear();
	for (std::vector<LLPointer<LLViewerFetchedTexture> >::iterator iter = image_list.begin();
		 iter != image_list.end(); ++iter)
	{
		LLViewerFetchedTexture* imagep = *iter;
		imagep->processTextureStats();
		F32 decode_priority = imagep->calcDecodePriority();
		imagep->setDecodePriority(decode_priority);
		addImageToList(imagep);
	}
	image_list.clear();
	for (image_priority_list_t::iterator iter = mImageList.begin();
		 iter != mImageList.end(); )
	{
		LLViewerFetchedTexture* imagep = *iter++;
		imagep->updateFetch();
	}
	S32 fetch_pending = 0;
	while (1)
	{
		LLAppViewer::instance()->getTextureCache()->update(1);
		LLAppViewer::instance()->getImageDecodeThread()->update(1);
		fetch_pending = LLAppViewer::instance()->getTextureFetch()->update(1);
		if (fetch_pending == 0 || timer.getElapsedTimeF32() > max_time)
		{
			break;
		}
	}
	for (image_priority_list_t::iterator iter = mImageList.begin();
		 iter != mImageList.end(); )
	{
		LLViewerFetchedTexture* imagep = *iter++;
		imagep->updateFetch();
	}
	max_time -= timer.getElapsedTimeF32();
	max_time = llmax(max_time, .001f);
	max_time -= updateImagesLoadingFastCache(max_time);
	F32 create_time = updateImagesCreateTextures(max_time);
	LL_DEBUGS("ViewerImages") << "decodeAllImages() took " << timer.getElapsedTimeF32() << " seconds. "
	<< " fetch_pending " << fetch_pending
	<< " create_time " << create_time
	<< LL_ENDL;
}
BOOL LLViewerTextureList::createUploadFile(const std::string& filename,
										 const std::string& out_filename,
										 const U8 codec)
{
	LLPointer<LLImageFormatted> image = LLImageFormatted::createFromType(codec);
	if (image.isNull())
	{
		LLImage::setLastError("Couldn't open the image to be uploaded.");
		return FALSE;
	}
	if (!image->load(filename))
	{
		LLImage::setLastError("Couldn't load the image to be uploaded.");
		return FALSE;
	}
	LLPointer<LLImageRaw> raw_image = new LLImageRaw;
	if (!image->decode(raw_image, 0.0f))
	{
		LLImage::setLastError("Couldn't decode the image to be uploaded.");
		return FALSE;
	}
	if ((image->getComponents() != 3) && (image->getComponents() != 4))
	{
		LLImage::setLastError("Image files with less than 3 or more than 4 components are not supported.");
		return FALSE;
	}
	LLPointer<LLImageJ2C> compressedImage = convertToUploadFile(raw_image);
	if (compressedImage.isNull())
	{
		LLImage::setLastError("Couldn't convert the image to jpeg2000.");
		LL_INFOS() << "Couldn't convert to j2c, file : " << filename << LL_ENDL;
		return FALSE;
	}
	if (!compressedImage->save(out_filename))
	{
		LLImage::setLastError("Couldn't create the jpeg2000 image for upload.");
		LL_INFOS() << "Couldn't create output file : " << out_filename << LL_ENDL;
		return FALSE;
	}
	return verifyUploadFile(out_filename, codec);
}
static bool positive_power_of_two(int dim)
{
  return dim > 0 && !(dim & (dim - 1));
}
BOOL LLViewerTextureList::verifyUploadFile(const std::string& out_filename, const U8 codec)
{
	LLPointer<LLImageJ2C> integrity_test = new LLImageJ2C;
	if (!integrity_test->loadAndValidate( out_filename ))
	{
		LLImage::setLastError(std::string("The ") + ((codec == IMG_CODEC_J2C) ? "" : "created ") + "jpeg2000 image is corrupt: " + LLImage::getLastError());
		LL_INFOS() << "Image file : " << out_filename << " is corrupt" << LL_ENDL;
		return FALSE;
	}
	if (codec == IMG_CODEC_J2C)
	{
		if (integrity_test->getComponents() < 3 || integrity_test->getComponents() > 4)
		{
			LLImage::setLastError("Image files with less than 3 or more than 4 components are not supported.");
			return FALSE;
		}
		else if (!positive_power_of_two(integrity_test->getWidth()) ||
			     !positive_power_of_two(integrity_test->getHeight()))
		{
			LLImage::setLastError("The width or height is not a (positive) power of two.");
			return FALSE;
		}
	}
	return TRUE;
}
LLPointer<LLImageJ2C> LLViewerTextureList::convertToUploadFile(LLPointer<LLImageRaw> raw_image)
{
	raw_image->biasedScaleToPowerOfTwo(LLViewerFetchedTexture::MAX_IMAGE_SIZE_DEFAULT);
	LLPointer<LLImageJ2C> compressedImage = new LLImageJ2C();
	compressedImage->setRate(0.f);
	if (gSavedSettings.getBOOL("LosslessJ2CUpload") &&
		(raw_image->getWidth() * raw_image->getHeight() <= LL_IMAGE_REZ_LOSSLESS_CUTOFF * LL_IMAGE_REZ_LOSSLESS_CUTOFF))
		compressedImage->setReversible(TRUE);
	if (!compressedImage->encode(raw_image, 0.0f))
	{
		LL_INFOS() << "convertToUploadFile : encode returns with error!!" << LL_ENDL;
		compressedImage = NULL;
	}
	return compressedImage;
}
S32Megabytes LLViewerTextureList::getMinVideoRamSetting()
{
	S32Megabytes system_ram = gSysMemory.getPhysicalMemoryKB();
	return (system_ram > S32Megabytes(1500)) ? S32Megabytes(64) : gMinVideoRam ;
}
S32Megabytes LLViewerTextureList::getMaxVideoRamSetting(bool get_recommended, float mem_multiplier)
{
	if (!std::isfinite(mem_multiplier))
		mem_multiplier = 1.f;
	S32Megabytes max_texmem;
	if (gGLManager.mVRAM != 0)
	{
		S32Megabytes max_vram(gGLManager.mVRAM);
		max_vram = llmax(max_vram, getMinVideoRamSetting());
		max_texmem = max_vram;
		if (!get_recommended)
			max_texmem *= 2;
	}
	else
	{
		if (!get_recommended)
		{
			max_texmem = S32Megabytes(512);
		}
		else if (gSavedSettings.getBOOL("NoHardwareProbe"))
		{
			max_texmem = S32Megabytes(512);
		}
		else
		{
			max_texmem = S32Megabytes(128);
		}
		LL_WARNS() << "VRAM amount not detected, defaulting to " << max_texmem << " MB" << LL_ENDL;
	}
	S32Megabytes system_ram = gSysMemory.getPhysicalMemoryKB();
	LL_INFOS() << "get_recommended: " << get_recommended << LL_ENDL;
	LL_INFOS() << "system_ram: " << system_ram << LL_ENDL;
	LL_INFOS() << "max_texmem: " << max_texmem << LL_ENDL;
#if LL_WINDOWS
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (GlobalMemoryStatusEx(&memstat) && memstat.ullTotalPhys > 0)
	{
		const S32 phys_mb = (S32)(memstat.ullTotalPhys / (1024ULL * 1024ULL));
		const S32 shared_cap = llmax(256, phys_mb / 4);
		if (gGLManager.mVRAM > shared_cap * 2)
		{
			max_texmem = llmin(max_texmem, S32Megabytes(shared_cap));
		}
	}
#endif
	const int instances = llmax(1, LLMemory::getActiveInstanceCount());
	if (get_recommended)
		max_texmem = llmin(S32Megabytes(max_texmem * .5f), system_ram / (2 + instances));
	else
		max_texmem = llmin(max_texmem, system_ram / llmax(1, instances));
	max_texmem = llmin(max_texmem, (S32Megabytes) (mem_multiplier * max_texmem));
	if (instances > 1)
	{
		max_texmem = llmax(getMinVideoRamSetting(), max_texmem / instances);
	}
	max_texmem = llclamp(max_texmem, getMinVideoRamSetting(), gMaxVideoRam);
	return max_texmem;
}
void LLViewerTextureList::allynEmergencyMemoryPurge(bool drop_cached)
{
	S64 global_raw = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
	const S64 raw_limit = AllynLoad::state().raw_limit.load();
	if (global_raw <= raw_limit && !drop_cached)
	{
		return;
	}
	if (!drop_cached && !mCreateTextureList.empty())
	{
		updateImagesCreateTextures(AllynLoad::focused() ? 0.12f : 0.06f);
		global_raw = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
		if (global_raw <= raw_limit && !drop_cached)
		{
			return;
		}
	}
	const S64 before = global_raw;
	S32 purged = 0;
	const S32 purge_cap = drop_cached ? S32_MAX : (global_raw > raw_limit * 2 ? 512 : 128);
	for (image_priority_list_t::iterator iter = mImageList.begin();
		iter != mImageList.end() && purged < purge_cap; ++iter)
	{
		LLViewerFetchedTexture* image = *iter;
		if (!image)
		{
			continue;
		}
		if (mCreateTextureList.find(image) != mCreateTextureList.end())
		{
			continue;
		}
		const bool has_cached = drop_cached && image->getCachedRawImage() != NULL;
		if (image->getRawImage() == NULL && !has_cached)
		{
			continue;
		}
		if (!image->hasGLTexture() && !has_cached)
		{
			continue;
		}
		image->allynReleaseRawMemory(drop_cached);
		++purged;
		if (!drop_cached && (*AIAccess<S64>(LLImageRaw::sGlobalRawMemory)) <= raw_limit)
		{
			break;
		}
	}
	global_raw = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
	if (purged > 0 || global_raw != before)
	{
		LL_WARNS("AppInit") << "Allyn emergency raw purge: " << purged
			<< " images, raw " << (before >> 20) << "MB -> " << (global_raw >> 20) << "MB"
			<< " limit " << (raw_limit >> 20) << "MB" << LL_ENDL;
	}
}
const S32Megabytes VIDEO_CARD_FRAMEBUFFER_MEM_MIN(12);
const S32Megabytes VIDEO_CARD_FRAMEBUFFER_MEM_MAX(512);
const S32Megabytes MIN_MEM_FOR_NON_TEXTURE(16);
void LLViewerTextureList::updateMaxResidentTexMem(S32Megabytes mem)
{
	const S32Megabytes cur_mem(gSavedSettings.getS32("TextureMemory"));
	F32 mem_multiplier = gSavedSettings.getF32("RenderTextureMemoryMultiple");
	if (!std::isfinite(mem_multiplier))
		mem_multiplier = 1.f;
	const S32Megabytes default_mem = getMaxVideoRamSetting(true, mem_multiplier);
	const S32Megabytes max_mem = getMaxVideoRamSetting(false, mem_multiplier);
	const S32Megabytes min_mem = getMinVideoRamSetting();
	if (mem == 0)
	{
		mem = cur_mem > (S32Bytes)0 ? cur_mem : default_mem;
	}
	else if (mem < 0)
	{
		mem = default_mem;
	}
	S32Megabytes reported_mem = llclamp(mem, min_mem, max_mem);
	if (reported_mem != cur_mem)
	{
		gSavedSettings.setS32("TextureMemory", reported_mem.value());
		return;
	}
	S32Megabytes fb_mem = llmin(llmax(VIDEO_CARD_FRAMEBUFFER_MEM_MIN, mem / 4), VIDEO_CARD_FRAMEBUFFER_MEM_MAX);
	S32Megabytes misc_mem = llmax(MIN_MEM_FOR_NON_TEXTURE, mem / 5);
	mMaxTotalTextureMemInMegaBytes = llmin(mem - misc_mem, max_mem);
	mMaxResidentTexMemInMegaBytes = llmin(mem - misc_mem - fb_mem, max_mem);
	LL_INFOS() << "Available Texture Memory set to: " << mMaxResidentTexMemInMegaBytes << LL_ENDL;
	LL_INFOS() << "Total Texture Memory set to: " << mMaxTotalTextureMemInMegaBytes << LL_ENDL;
}
void LLViewerTextureList::receiveImageHeader(LLMessageSystem *msg, void **user_data)
{
	static LLCachedControl<bool> log_texture_traffic(gSavedSettings,"LogTextureNetworkTraffic") ;
	LL_RECORD_BLOCK_TIME(FTM_PROCESS_IMAGES);
	LLUUID id;
	char ip_string[256];
	u32_to_ip_string(msg->getSenderIP(),ip_string);
	U32Bytes received_size ;
	if (msg->getReceiveCompressedSize())
	{
		received_size = (U32Bytes)msg->getReceiveCompressedSize() ;
	}
	else
	{
		received_size = (U32Bytes)msg->getReceiveSize() ;
	}
	gTextureList.sTextureBits += received_size;
	gTextureList.sTexturePackets++;
	U8 codec;
	U16 packets;
	U32 totalbytes;
	msg->getUUIDFast(_PREHASH_ImageID, _PREHASH_ID, id);
	msg->getU8Fast(_PREHASH_ImageID, _PREHASH_Codec, codec);
	msg->getU16Fast(_PREHASH_ImageID, _PREHASH_Packets, packets);
	msg->getU32Fast(_PREHASH_ImageID, _PREHASH_Size, totalbytes);
	S32 data_size = msg->getSizeFast(_PREHASH_ImageData, _PREHASH_Data);
	if (!data_size)
	{
		return;
	}
	if (data_size < 0)
	{
		LL_ERRS() << "image header chunk size was negative: "
		<< data_size << LL_ENDL;
		return;
	}
	U8 *data = new U8[data_size];
	msg->getBinaryDataFast(_PREHASH_ImageData, _PREHASH_Data, data, data_size);
	LLViewerFetchedTexture *image = LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, TRUE, LLGLTexture::BOOST_NONE, LLViewerTexture::LOD_TEXTURE);
	if (!image)
	{
		delete [] data;
		return;
	}
	if(log_texture_traffic)
	{
		gTotalTextureBytesPerBoostLevel[image->getBoostLevel()] += received_size ;
	}
	bool res = LLAppViewer::getTextureFetch()->receiveImageHeader(msg->getSender(), id, codec, packets, totalbytes, data_size, data);
	if (!res)
	{
		delete[] data;
	}
}
void LLViewerTextureList::receiveImagePacket(LLMessageSystem *msg, void **user_data)
{
	static LLCachedControl<bool> log_texture_traffic(gSavedSettings,"LogTextureNetworkTraffic") ;
	LL_RECORD_BLOCK_TIME(FTM_PROCESS_IMAGES);
	LLUUID id;
	U16 packet_num;
	char ip_string[256];
	u32_to_ip_string(msg->getSenderIP(),ip_string);
	U32Bytes received_size ;
	if (msg->getReceiveCompressedSize())
	{
		received_size = (U32Bytes)msg->getReceiveCompressedSize() ;
	}
	else
	{
		received_size = (U32Bytes)msg->getReceiveSize() ;
	}
	gTextureList.sTextureBits += received_size;
	gTextureList.sTexturePackets++;
	msg->getUUIDFast(_PREHASH_ImageID, _PREHASH_ID, id);
	msg->getU16Fast(_PREHASH_ImageID, _PREHASH_Packet, packet_num);
	S32 data_size = msg->getSizeFast(_PREHASH_ImageData, _PREHASH_Data);
	if (!data_size)
	{
		return;
	}
	if (data_size < 0)
	{
		LL_ERRS() << "image data chunk size was negative: "
		<< data_size << LL_ENDL;
		return;
	}
	if (data_size > MTUBYTES)
	{
		LL_ERRS() << "image data chunk too large: " << data_size << " bytes" << LL_ENDL;
		return;
	}
	U8 *data = new U8[data_size];
	msg->getBinaryDataFast(_PREHASH_ImageData, _PREHASH_Data, data, data_size);
	LLViewerFetchedTexture *image = LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, TRUE, LLGLTexture::BOOST_NONE, LLViewerTexture::LOD_TEXTURE);
	if (!image)
	{
		delete [] data;
		return;
	}
	if(log_texture_traffic)
	{
		gTotalTextureBytesPerBoostLevel[image->getBoostLevel()] += received_size ;
	}
	bool res = LLAppViewer::getTextureFetch()->receiveImagePacket(msg->getSender(), id, packet_num, data_size, data);
	if (!res)
	{
		delete[] data;
	}
}
void LLViewerTextureList::processImageNotInDatabase(LLMessageSystem *msg,void **user_data)
{
	LL_RECORD_BLOCK_TIME(FTM_PROCESS_IMAGES);
	LLUUID image_id;
	msg->getUUIDFast(_PREHASH_ImageID, _PREHASH_ID, image_id);
	LLViewerFetchedTexture* image = gTextureList.findImage( image_id, TEX_LIST_STANDARD);
	if( image )
	{
		LL_WARNS() << "Image not in db" << LL_ENDL;
		image->setIsMissingAsset();
	}
    image = gTextureList.findImage(image_id, TEX_LIST_SCALE);
    if (image)
    {
        LL_WARNS() << "Icon not in db" << LL_ENDL;
        image->setIsMissingAsset();
    }
}
void LLUIImageList::cleanUp()
{
	mUIImages.clear();
	mUITextureList.clear() ;
}
LLUIImagePtr LLUIImageList::getUIImageByID(const LLUUID& image_id, S32 priority)
{
	std::string image_name = image_id.asString();
	uuid_ui_image_map_t::iterator found_it = mUIImages.find(image_name);
	if (found_it != mUIImages.end())
	{
		return found_it->second;
	}
	const BOOL use_mips = FALSE;
	const LLRect scale_rect = LLRect::null;
	const LLRect clip_rect = LLRect::null;
	return loadUIImageByID(image_id, use_mips, scale_rect, clip_rect, (LLViewerTexture::EBoostLevel)priority);
}
LLUIImagePtr LLUIImageList::getUIImage(const std::string& image_name, S32 priority)
{
	uuid_ui_image_map_t::iterator found_it = mUIImages.find(image_name);
	if (found_it != mUIImages.end())
	{
		return found_it->second;
	}
	const BOOL use_mips = FALSE;
	const LLRect scale_rect = LLRect::null;
	const LLRect clip_rect = LLRect::null;
	return loadUIImageByName(image_name, image_name, use_mips, scale_rect, clip_rect, (LLViewerTexture::EBoostLevel)priority);
}
LLUIImagePtr LLUIImageList::loadUIImageByName(const std::string& name, const std::string& filename,
											  BOOL use_mips, const LLRect& scale_rect, const LLRect& clip_rect, LLViewerTexture::EBoostLevel boost_priority,
											  LLUIImage::EScaleStyle scale_style)
{
	if (boost_priority == LLGLTexture::BOOST_NONE)
	{
		boost_priority = LLGLTexture::BOOST_UI;
	}
	LLViewerFetchedTexture* imagep = LLViewerTextureManager::getFetchedTextureFromFile(filename, FTT_LOCAL_FILE, MIPMAP_NO, boost_priority);
	return loadUIImage(imagep, name, use_mips, scale_rect, clip_rect, scale_style);
}
LLUIImagePtr LLUIImageList::loadUIImageByID(const LLUUID& id,
											BOOL use_mips, const LLRect& scale_rect, const LLRect& clip_rect, LLViewerTexture::EBoostLevel boost_priority,
											LLUIImage::EScaleStyle scale_style)
{
	if (boost_priority == LLGLTexture::BOOST_NONE)
	{
		boost_priority = LLGLTexture::BOOST_UI;
	}
	LLViewerFetchedTexture* imagep = LLViewerTextureManager::getFetchedTexture(id, FTT_DEFAULT, MIPMAP_NO, boost_priority);
	return loadUIImage(imagep, id.asString(), use_mips, scale_rect, clip_rect, scale_style);
}
LLUIImagePtr LLUIImageList::loadUIImage(LLViewerFetchedTexture* imagep, const std::string& name, BOOL use_mips, const LLRect& scale_rect, const LLRect& clip_rect,
										LLUIImage::EScaleStyle scale_style)
{
	if (!imagep) return NULL;
	imagep->setAddressMode(LLTexUnit::TAM_CLAMP);
	imagep->getGLTexture()->setAllowCompression(false);
	LLUIImagePtr new_imagep = new LLUIImage(name, imagep);
	new_imagep->setScaleStyle(scale_style);
	if (imagep->getBoostLevel() != LLGLTexture::BOOST_ICON &&
		imagep->getBoostLevel() != LLGLTexture::BOOST_PREVIEW)
	{
		imagep->setNoDelete();
		mUIImages.insert(std::make_pair(name, new_imagep));
		mUITextureList.push_back(imagep);
	}
	if (imagep->getDiscardLevel() < 0
		&& (imagep->getBoostLevel() == LLGLTexture::BOOST_UI
			|| imagep->getBoostLevel() == LLGLTexture::BOOST_ICON
			|| imagep->getBoostLevel() == LLGLTexture::BOOST_PREVIEW))
	{
		gTextureList.forceImmediateUpdate(imagep);
	}
	if(imagep->getBoostLevel() == LLGLTexture::BOOST_UI)
	{
		LLUIImageLoadData* datap = new LLUIImageLoadData;
		datap->mImageName = name;
		datap->mImageScaleRegion = scale_rect;
		datap->mImageClipRegion = clip_rect;
		imagep->setLoadedCallback(onUIImageLoaded, 0, FALSE, FALSE, datap, NULL);
		if (imagep->getDiscardLevel() >= 0)
		{
			onUIImageLoaded(TRUE, imagep, NULL, NULL, imagep->getDiscardLevel(), FALSE, datap);
		}
	}
	return new_imagep;
}
LLUIImagePtr LLUIImageList::preloadUIImage(const std::string& name, const std::string& filename, BOOL use_mips, const LLRect& scale_rect, const LLRect& clip_rect, LLUIImage::EScaleStyle scale_style)
{
	uuid_ui_image_map_t::iterator found_it = mUIImages.find(name);
	if (found_it != mUIImages.end())
	{
		LL_ERRS() << "UI Image " << name << " already loaded." << LL_ENDL;
	}
	return loadUIImageByName(name, filename, use_mips, scale_rect, clip_rect, LLGLTexture::BOOST_UI, scale_style);
}
void LLUIImageList::onUIImageLoaded( BOOL success, LLViewerFetchedTexture *src_vi, LLImageRaw* src, LLImageRaw* src_aux, S32 discard_level, BOOL final, void* user_data )
{
	if (!user_data)
	{
		return;
	}
	if (!success)
	{
		if (final)
		{
			delete (LLUIImageLoadData*)user_data;
		}
		return;
	}
	LLUIImageLoadData* image_datap = (LLUIImageLoadData*)user_data;
	std::string ui_image_name = image_datap->mImageName;
	LLRect scale_rect = image_datap->mImageScaleRegion;
	LLRect clip_rect = image_datap->mImageClipRegion;
	LLUIImageList* instance = getInstance();
	uuid_ui_image_map_t::iterator found_it = instance->mUIImages.find(ui_image_name);
	if (found_it != instance->mUIImages.end())
	{
		LLUIImagePtr imagep = found_it->second;
		if (imagep.notNull() && src_vi && (src_vi->getUrl().compare(0, 7, "file://")==0))
		{
			const F32 tex_w = (F32)llmax(src_vi->getFullWidth(), src_vi->getWidth(0));
			const F32 tex_h = (F32)llmax(src_vi->getFullHeight(), src_vi->getHeight(0));
			const F32 orig_w = (F32)src_vi->getOriginalWidth();
			const F32 orig_h = (F32)src_vi->getOriginalHeight();
			if (tex_w > 1.f && tex_h > 1.f && orig_w > 0.f && orig_h > 0.f)
			{
				const F32 clip_x = llclamp(orig_w / tex_w, 0.f, 1.f);
				const F32 clip_y = llclamp(orig_h / tex_h, 0.f, 1.f);
				if (clip_rect != LLRect::null)
				{
					imagep->setClipRegion(LLRectf(llclamp((F32)clip_rect.mLeft / tex_w, 0.f, 1.f),
												llclamp((F32)clip_rect.mTop / tex_h, 0.f, 1.f),
												llclamp((F32)clip_rect.mRight / tex_w, 0.f, 1.f),
												llclamp((F32)clip_rect.mBottom / tex_h, 0.f, 1.f)));
				}
				else
				{
					imagep->setClipRegion(LLRectf(0.f, clip_y, clip_x, 0.f));
				}
				if (scale_rect != LLRect::null)
				{
					const F32 image_w = (F32)llmax(imagep->getWidth(), 1);
					const F32 image_h = (F32)llmax(imagep->getHeight(), 1);
					imagep->setScaleRegion(
						LLRectf(llclamp((F32)scale_rect.mLeft / image_w, 0.f, 1.f),
							llclamp((F32)scale_rect.mTop / image_h, 0.f, 1.f),
							llclamp((F32)scale_rect.mRight / image_w, 0.f, 1.f),
							llclamp((F32)scale_rect.mBottom / image_h, 0.f, 1.f)));
				}
				imagep->onImageLoaded();
			}
		}
	}
	if (final)
	{
		delete image_datap;
	}
}
namespace LLInitParam
{
	template<>
	struct TypeValues<LLUIImage::EScaleStyle> : public TypeValuesHelper<LLUIImage::EScaleStyle>
	{
		static void declareValues()
		{
			declare("scale_inner",	LLUIImage::SCALE_INNER);
			declare("scale_outer",	LLUIImage::SCALE_OUTER);
		}
	};
}
struct UIImageDeclaration : public LLInitParam::Block<UIImageDeclaration>
{
	Mandatory<std::string>		name;
	Optional<std::string>		file_name;
	Optional<bool>				preload;
	Optional<LLRect>			scale;
	Optional<LLRect>			clip;
	Optional<bool>				use_mips;
	Optional<LLUIImage::EScaleStyle> scale_type;
	UIImageDeclaration()
	:	name("name"),
		file_name("file_name"),
		preload("preload", false),
		scale("scale"),
		clip("clip"),
		use_mips("use_mips", false),
		scale_type("scale_type", LLUIImage::SCALE_INNER)
	{}
};
struct UIImageDeclarations : public LLInitParam::Block<UIImageDeclarations>
{
	Mandatory<S32>	version;
	Multiple<UIImageDeclaration> textures;
	UIImageDeclarations()
	:	version("version"),
		textures("texture")
	{}
};
bool LLUIImageList::initFromFile()
{
	std::vector<std::string> textures_paths =
		gDirUtilp->findSkinnedFilenames(LLDir::TEXTURES, "textures.xml", LLDir::ALL_SKINS);
	std::vector<std::string>::const_iterator pi(textures_paths.begin()), pend(textures_paths.end());
	if (pi == pend)
	{
		LL_WARNS() << "No textures.xml found in skins directories" << LL_ENDL;
		return false;
	}
	LLXMLNodePtr root;
	if (!LLXMLNode::parseFile(*pi, root, NULL))
	{
		LL_WARNS() << "Unable to parse UI image list file " << *pi << LL_ENDL;
		return false;
	}
	if (!root->hasAttribute("version"))
	{
		LL_WARNS() << "No valid version number in UI image list file " << *pi << LL_ENDL;
		return false;
	}
	UIImageDeclarations images;
	LLXUIParser parser;
	parser.readXUI(root, images, *pi);
	while (++pi != pend)
	{
		LLXMLNodePtr update_root;
		if (LLXMLNode::parseFile(*pi, update_root, NULL))
		{
			parser.readXUI(update_root, images, *pi);
		}
	}
	if (!images.validateBlock()) return false;
	std::map<std::string, UIImageDeclaration> merged_declarations;
	for (LLInitParam::ParamIterator<UIImageDeclaration>::const_iterator image_it = images.textures.begin();
		image_it != images.textures.end();
		++image_it)
	{
		merged_declarations[image_it->name].overwriteFrom(*image_it);
	}
	enum e_decode_pass
	{
		PASS_DECODE_NOW,
		PASS_DECODE_LATER,
		NUM_PASSES
	};
	for (S32 cur_pass = PASS_DECODE_NOW; cur_pass < NUM_PASSES; cur_pass++)
	{
		for (std::map<std::string, UIImageDeclaration>::const_iterator image_it = merged_declarations.begin();
			image_it != merged_declarations.end();
			++image_it)
		{
			const UIImageDeclaration& image = image_it->second;
			std::string file_name = image.file_name.isProvided() ? image.file_name() : image.name();
			enum e_decode_pass decode_pass = image.preload ? PASS_DECODE_NOW : PASS_DECODE_LATER;
			if (decode_pass != cur_pass)
			{
				continue;
			}
			preloadUIImage(image.name, file_name, image.use_mips, image.scale, image.clip, image.scale_type);
		}
		if (cur_pass == PASS_DECODE_NOW && !gSavedSettings.getBOOL("NoPreload"))
		{
			gTextureList.decodeAllImages(10.f);
		}
	}
	return true;
}
