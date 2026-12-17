/** 
 * @file llviewertexture.cpp
 * @brief Object which handles a received image (and associated texture(s))
 *
 * $LicenseInfo:firstyear=2000&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 * Modifications Copyright (C) 2026 - Allyn Viewer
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
 * 
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */
#include "llviewerprecompiledheaders.h"
#include "llviewertexture.h"
#include "imageids.h"
#include "llmath.h"
#include "llerror.h"
#include "llgl.h"
#include "llglheaders.h"
#include "llhost.h"
#include "llimage.h"
#include "llimagebmp.h"
#include "llimagej2c.h"
#include "llimagetga.h"
#include "llstl.h"
#include "llvfile.h"
#include "llvfs.h"
#include "message.h"
#include "lltimer.h"
#include "llimagegl.h"
#include "lldrawpool.h"
#include "lltexturefetch.h"
#include "llviewertexturelist.h"
#include "llviewercontrol.h"
#include "pipeline.h"
#include "llmemory.h"
#include "llappviewer.h"
#include "llface.h"
#include "llviewerobject.h"
#include "llvoavatar.h"
#include "llviewercamera.h"
#include "lltextureentry.h"
#include "lltexturemanagerbridge.h"
#include "llmediaentry.h"
#include "llvovolume.h"
#include "llviewermedia.h"
#include "lltexturecache.h"
const S32Megabytes gMinVideoRam(32);
const S32Megabytes gMaxVideoRam(2048*4);
LLPointer<LLViewerTexture>        LLViewerTexture::sNullImagep = NULL;
LLPointer<LLViewerTexture>        LLViewerTexture::sBlackImagep = NULL;
LLPointer<LLViewerFetchedTexture> LLViewerFetchedTexture::sMissingAssetImagep = NULL;
LLPointer<LLViewerFetchedTexture> LLViewerFetchedTexture::sWhiteImagep = NULL;
LLPointer<LLViewerFetchedTexture> LLViewerFetchedTexture::sDefaultImagep = NULL;
LLPointer<LLViewerFetchedTexture> LLViewerFetchedTexture::sSmokeImagep = NULL;
LLPointer<LLViewerFetchedTexture> LLViewerFetchedTexture::sFlatNormalImagep = NULL;
LLViewerMediaTexture::media_map_t LLViewerMediaTexture::sMediaMap;
#if 0
LLTexturePipelineTester* LLViewerTextureManager::sTesterp = NULL;
#endif
const std::string sTesterName("TextureTester");
S32 LLViewerTexture::sImageCount = 0;
S32 LLViewerTexture::sRawCount = 0;
S32 LLViewerTexture::sAuxCount = 0;
LLFrameTimer LLViewerTexture::sEvaluationTimer;
F32 LLViewerTexture::sDesiredDiscardBias = 0.f;
F32 LLViewerTexture::sDesiredDiscardScale = 1.1f;
S64Bytes LLViewerTexture::sBoundTextureMemory;
S64Bytes LLViewerTexture::sTotalTextureMemory;
S32Megabytes LLViewerTexture::sMaxBoundTextureMemory;
S32Megabytes LLViewerTexture::sMaxTotalTextureMem;
S64Bytes LLViewerTexture::sMaxDesiredTextureMem;
S32 LLViewerTexture::sCameraMovingDiscardBias = 0;
F32 LLViewerTexture::sCameraMovingBias = 0.0f;
S32 LLViewerTexture::sMaxSculptRez = 128;
const S32 MAX_CACHED_RAW_IMAGE_AREA = 64 * 64;
const S32 MAX_CACHED_RAW_SCULPT_IMAGE_AREA = LLViewerTexture::sMaxSculptRez * LLViewerTexture::sMaxSculptRez;
const S32 MAX_CACHED_RAW_TERRAIN_IMAGE_AREA = 128 * 128;
const S32 DEFAULT_ICON_DIMENTIONS = 32;
S32 LLViewerTexture::sMinLargeImageSize = 65536;
S32 LLViewerTexture::sMaxSmallImageSize = MAX_CACHED_RAW_IMAGE_AREA;
BOOL LLViewerTexture::sFreezeImageScalingDown = FALSE;
F32 LLViewerTexture::sCurrentTime = 0.0f;
F32  LLViewerTexture::sTexelPixelRatio = 1.0f;
LLViewerTexture::EDebugTexels LLViewerTexture::sDebugTexelsMode = LLViewerTexture::DEBUG_TEXELS_OFF;
const F32 desired_discard_bias_min = -2.0f;
const F32 desired_discard_bias_max = (F32)MAX_DISCARD_LEVEL;
const F64 log_2 = log(2.0);
const U32 DESIRED_NORMAL_TEXTURE_SIZE = (U32)LLViewerFetchedTexture::MAX_IMAGE_SIZE_DEFAULT;
LLLoadedCallbackEntry::LLLoadedCallbackEntry(loaded_callback_func cb,
					  S32 discard_level,
					  BOOL need_imageraw,
					  void* userdata,
					  LLLoadedCallbackEntry::source_callback_list_t* src_callback_list,
					  LLViewerFetchedTexture* target,
					  BOOL pause)
	: mCallback(cb),
	  mLastUsedDiscard(MAX_DISCARD_LEVEL+1),
	  mDesiredDiscard(discard_level),
	  mNeedsImageRaw(need_imageraw),
	  mUserData(userdata),
	  mSourceCallbackList(src_callback_list),
	  mPaused(pause)
{
	if(mSourceCallbackList)
	{
        mSourceCallbackList->insert(LLTextureKey(target->getID(), (ETexListType)target->getTextureListType()));
	}
}
LLLoadedCallbackEntry::~LLLoadedCallbackEntry()
{
}
void LLLoadedCallbackEntry::removeTexture(LLViewerFetchedTexture* tex)
{
	if(mSourceCallbackList)
	{
		mSourceCallbackList->erase(LLTextureKey(tex->getID(), (ETexListType)tex->getTextureListType()));
	}
}
void LLLoadedCallbackEntry::cleanUpCallbackList(LLLoadedCallbackEntry::source_callback_list_t* callback_list)
{
	if(callback_list && !callback_list->empty())
	{
		for(LLLoadedCallbackEntry::source_callback_list_t::iterator iter = callback_list->begin();
				iter != callback_list->end(); ++iter)
		{
			LLViewerFetchedTexture* tex = gTextureList.findImage(*iter);
			if(tex)
			{
				tex->deleteCallbackEntry(callback_list);
			}
		}
		callback_list->clear();
	}
}
LLViewerMediaTexture* LLViewerTextureManager::createMediaTexture(const LLUUID &media_id, BOOL usemipmaps, LLImageGL* gl_image)
{
	return new LLViewerMediaTexture(media_id, usemipmaps, gl_image);
}
void LLViewerTextureManager::findFetchedTextures(const LLUUID& id, std::vector<LLViewerFetchedTexture*> &output)
{
    return gTextureList.findTexturesByID(id, output);
}
void  LLViewerTextureManager::findTextures(const LLUUID& id, std::vector<LLViewerTexture*> &output)
{
    std::vector<LLViewerFetchedTexture*> fetched_output;
    gTextureList.findTexturesByID(id, fetched_output);
    std::vector<LLViewerFetchedTexture*>::iterator iter = fetched_output.begin();
    while (iter != fetched_output.end())
    {
        output.push_back(*iter);
        iter++;
    }
    if (output.empty())
    {
        LLViewerTexture* tex;
        tex = LLViewerTextureManager::findMediaTexture(id);
        if (tex)
        {
            output.push_back(tex);
        }
    }
}
LLViewerFetchedTexture* LLViewerTextureManager::findFetchedTexture(const LLUUID& id, S32 tex_type)
{
    return gTextureList.findImage(id, (ETexListType)tex_type);
}
LLViewerMediaTexture* LLViewerTextureManager::findMediaTexture(const LLUUID &media_id)
{
	return LLViewerMediaTexture::findMediaTexture(media_id);
}
LLViewerMediaTexture*  LLViewerTextureManager::getMediaTexture(const LLUUID& id, BOOL usemipmaps, LLImageGL* gl_image)
{
	LLViewerMediaTexture* tex = LLViewerMediaTexture::findMediaTexture(id);
	if(!tex)
	{
		tex = LLViewerTextureManager::createMediaTexture(id, usemipmaps, gl_image);
	}
	tex->initVirtualSize();
	return tex;
}
LLViewerFetchedTexture* LLViewerTextureManager::staticCastToFetchedTexture(LLTexture* tex, BOOL report_error)
{
	if(!tex)
	{
		return NULL;
	}
	S8 type = tex->getType();
	if(type == LLViewerTexture::FETCHED_TEXTURE || type == LLViewerTexture::LOD_TEXTURE)
	{
		return static_cast<LLViewerFetchedTexture*>(tex);
	}
	if(report_error)
	{
		LL_ERRS() << "not a fetched texture type: " << type << LL_ENDL;
	}
	return NULL;
}
LLPointer<LLViewerTexture> LLViewerTextureManager::getLocalTexture(BOOL usemipmaps, BOOL generate_gl_tex)
{
	LLPointer<LLViewerTexture> tex = new LLViewerTexture(usemipmaps);
	if(generate_gl_tex)
	{
		tex->generateGLTexture();
		tex->setCategory(LLGLTexture::LOCAL);
	}
	return tex;
}
LLPointer<LLViewerTexture> LLViewerTextureManager::getLocalTexture(const LLUUID& id, BOOL usemipmaps, BOOL generate_gl_tex)
{
	LLPointer<LLViewerTexture> tex = new LLViewerTexture(id, usemipmaps);
	if(generate_gl_tex)
	{
		tex->generateGLTexture();
		tex->setCategory(LLGLTexture::LOCAL);
	}
	return tex;
}
LLPointer<LLViewerTexture> LLViewerTextureManager::getLocalTexture(const LLImageRaw* raw, BOOL usemipmaps)
{
	LLPointer<LLViewerTexture> tex = new LLViewerTexture(raw, usemipmaps);
	tex->setCategory(LLGLTexture::LOCAL);
	return tex;
}
LLPointer<LLViewerTexture> LLViewerTextureManager::getLocalTexture(const U32 width, const U32 height, const U8 components, BOOL usemipmaps, BOOL generate_gl_tex)
{
	LLPointer<LLViewerTexture> tex = new LLViewerTexture(width, height, components, usemipmaps);
	if(generate_gl_tex)
	{
		tex->generateGLTexture();
		tex->setCategory(LLGLTexture::LOCAL);
	}
	return tex;
}
LLViewerFetchedTexture* LLViewerTextureManager::getFetchedTexture(
	                                               const LLUUID &image_id,
												   FTType f_type,
												   BOOL usemipmaps,
												   LLViewerTexture::EBoostLevel boost_priority,
												   S8 texture_type,
												   LLGLint internal_format,
												   LLGLenum primary_format,
												   LLHost request_from_host)
{
	return gTextureList.getImage(image_id, f_type, usemipmaps, boost_priority, texture_type, internal_format, primary_format, request_from_host);
}
LLViewerFetchedTexture* LLViewerTextureManager::getFetchedTextureFromFile(
	                                               const std::string& filename,
												   FTType f_type,
												   BOOL usemipmaps,
												   LLViewerTexture::EBoostLevel boost_priority,
												   S8 texture_type,
												   LLGLint internal_format,
												   LLGLenum primary_format,
												   const LLUUID& force_id)
{
	return gTextureList.getImageFromFile(filename, f_type, usemipmaps, boost_priority, texture_type, internal_format, primary_format, force_id);
}
LLViewerFetchedTexture* LLViewerTextureManager::getFetchedTextureFromUrl(const std::string& url,
									 FTType f_type,
									 BOOL usemipmaps,
									 LLViewerTexture::EBoostLevel boost_priority,
									 S8 texture_type,
									 LLGLint internal_format,
									 LLGLenum primary_format,
									 const LLUUID& force_id
									 )
{
	return gTextureList.getImageFromUrl(url, f_type, usemipmaps, boost_priority, texture_type, internal_format, primary_format, force_id);
}
LLViewerFetchedTexture* LLViewerTextureManager::getFetchedTextureFromHost(const LLUUID& image_id, FTType f_type, LLHost host)
{
	return gTextureList.getImageFromHost(image_id, f_type, host);
}
class LLViewerTextureManagerBridge : public LLTextureManagerBridge
{
	LLPointer<LLGLTexture> getLocalTexture(BOOL usemipmaps = TRUE, BOOL generate_gl_tex = TRUE)
	{
		return LLViewerTextureManager::getLocalTexture(usemipmaps, generate_gl_tex);
	}
	LLPointer<LLGLTexture> getLocalTexture(const U32 width, const U32 height, const U8 components, BOOL usemipmaps, BOOL generate_gl_tex = TRUE)
	{
		return LLViewerTextureManager::getLocalTexture(width, height, components, usemipmaps, generate_gl_tex);
	}
	LLGLTexture* getFetchedTexture(const LLUUID &image_id)
	{
		return LLViewerTextureManager::getFetchedTexture(image_id);
	}
};
void LLViewerTextureManager::init()
{
	{
		LLPointer<LLImageRaw> raw = new LLImageRaw(1,1,3);
		raw->clear(0x77, 0x77, 0x77, 0xFF);
		LLViewerTexture::sNullImagep = LLViewerTextureManager::getLocalTexture(raw.get(), TRUE);
	}
	const S32 dim = 128;
	LLPointer<LLImageRaw> image_raw = new LLImageRaw(dim,dim,3);
	U8* data = image_raw->getData();
	memset(data, 0, dim * dim * 3);
	LLViewerTexture::sBlackImagep = LLViewerTextureManager::getLocalTexture(image_raw.get(), TRUE);
#if 1
	LLPointer<LLViewerFetchedTexture> imagep = LLViewerTextureManager::getFetchedTexture(IMG_DEFAULT);
	LLViewerFetchedTexture::sDefaultImagep = imagep;
	for (S32 i = 0; i<dim; i++)
	{
		for (S32 j = 0; j<dim; j++)
		{
#if 0
			const S32 border = 2;
			if (i<border || j<border || i>=(dim-border) || j>=(dim-border))
			{
				*data++ = 0xff;
				*data++ = 0xff;
				*data++ = 0xff;
			}
			else
#endif
			{
				*data++ = 0x7f;
				*data++ = 0x7f;
				*data++ = 0x7f;
			}
		}
	}
	imagep->createGLTexture(0, image_raw);
	imagep->setCachedRawImage(0, image_raw);
	image_raw = NULL;
#else
 	LLViewerFetchedTexture::sDefaultImagep = LLViewerTextureManager::getFetchedTexture(IMG_DEFAULT, FTT_DEFAULT, TRUE, LLGLTexture::BOOST_UI);
#endif
	LLViewerFetchedTexture::sDefaultImagep->dontDiscard();
	LLViewerFetchedTexture::sDefaultImagep->setCategory(LLGLTexture::OTHER);
 	LLViewerFetchedTexture::sSmokeImagep = LLViewerTextureManager::getFetchedTexture(IMG_SMOKE, FTT_DEFAULT, TRUE, LLGLTexture::BOOST_UI);
	LLViewerFetchedTexture::sSmokeImagep->setNoDelete();
	LLViewerTexture::initClass();
	gTextureManagerBridgep = new LLViewerTextureManagerBridge();
#if 0
	if (LLMetricPerformanceTesterBasic::isMetricLogRequested(sTesterName) && !LLMetricPerformanceTesterBasic::getTester(sTesterName))
	{
		sTesterp = new LLTexturePipelineTester();
		if (!sTesterp->isValid())
		{
			delete sTesterp;
			sTesterp = NULL;
		}
	}
#endif
}
void LLViewerTextureManager::cleanup()
{
	stop_glerror();
	delete gTextureManagerBridgep;
	LLImageGL::sDefaultGLTexture = NULL;
	LLViewerTexture::sNullImagep = NULL;
	LLViewerTexture::sBlackImagep = NULL;
	LLViewerFetchedTexture::sDefaultImagep = NULL;
	LLViewerFetchedTexture::sSmokeImagep = NULL;
	LLViewerFetchedTexture::sMissingAssetImagep = NULL;
	LLViewerFetchedTexture::sWhiteImagep = NULL;
	LLViewerFetchedTexture::sFlatNormalImagep = NULL;
	LLViewerMediaTexture::cleanUpClass();
}
void LLViewerTexture::initClass()
{
	LLImageGL::sDefaultGLTexture = LLViewerFetchedTexture::sDefaultImagep->getGLTexture();
	sTexelPixelRatio = gSavedSettings.getF32("TexelPixelRatio");
	if(gAuditTexture)
	{
		LLImageGL::setHighlightTexture(LLViewerTexture::OTHER);
	}
}
const F32 discard_bias_delta = .25f;
const F32 discard_delta_time = 0.5f;
const S32 min_non_tex_system_mem = (128<<20);
F32 texmem_lower_bound_scale = 0.85f;
F32 texmem_middle_bound_scale = 0.925f;
static LLTrace::BlockTimerStatHandle FTM_TEXTURE_MEMORY_CHECK("Memory Check");
bool LLViewerTexture::isMemoryForTextureLow()
{
	const F32 WAIT_TIME = 1.0f;
	static LLFrameTimer timer;
	if(timer.getElapsedTimeF32() < WAIT_TIME)
	{
		return false;
	}
	timer.reset();
	LL_RECORD_BLOCK_TIME(FTM_TEXTURE_MEMORY_CHECK);
	static const S32 MIN_FREE_VRAM_MB = 128;
	static const S32Megabytes MIN_FREE_MAIN_MEMORY(384);
	bool low_mem = false;
	bool shared_gpu = false;
#if LL_WINDOWS
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (GlobalMemoryStatusEx(&memstat) && memstat.ullTotalPhys > 0)
	{
		const S32 phys_mb = (S32)(memstat.ullTotalPhys / (1024ULL * 1024ULL));
		if (phys_mb > 0 && gGLManager.mVRAM > phys_mb / 2)
		{
			shared_gpu = true;
		}
		if (memstat.ullAvailPhys < (256ULL << 20))
		{
			low_mem = true;
		}
	}
#endif
	if (!shared_gpu)
	{
		if (gGLManager.mHasATIMemInfo)
		{
			S32 meminfo[4];
			glGetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI, meminfo);
			if ((meminfo[0] >> 10) < MIN_FREE_VRAM_MB)
			{
				low_mem = true;
			}
		}
		else if (gGLManager.mHasNVXMemInfo)
		{
			S32 free_kb = 0;
			glGetIntegerv(GL_GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX, &free_kb);
			if ((free_kb >> 10) < MIN_FREE_VRAM_MB)
			{
				low_mem = true;
			}
		}
	}
	if (!low_mem)
	{
		LLMemory::updateMemoryInfo();
		if (LLMemory::getAvailableMemKB() < MIN_FREE_MAIN_MEMORY)
		{
			low_mem = true;
		}
	}
	return low_mem;
}
static LLTrace::BlockTimerStatHandle FTM_TEXTURE_UPDATE_MEDIA("Media");
#if 0
static LLTrace::BlockTimerStatHandle FTM_TEXTURE_UPDATE_TEST("Test");
#endif
void LLViewerTexture::updateClass(const F32 velocity, const F32 angular_velocity)
{
	sCurrentTime = gFrameTimeSeconds;
#if 0
	LLTexturePipelineTester* tester = (LLTexturePipelineTester*)LLMetricPerformanceTesterBasic::getTester(sTesterName);
	if (tester)
	{
		LL_RECORD_BLOCK_TIME(FTM_TEXTURE_UPDATE_TEST);
		tester->update();
	}
#endif
	{
		LL_RECORD_BLOCK_TIME(FTM_TEXTURE_UPDATE_MEDIA);
		LLViewerMediaTexture::updateClass();
	}
	sBoundTextureMemory = LLImageGL::sBoundTextureMemory;
	sTotalTextureMemory = LLImageGL::sGlobalTextureMemory;
	sMaxBoundTextureMemory = gTextureList.getMaxResidentTexMem();
	sMaxTotalTextureMem = gTextureList.getMaxTotalTextureMem();
	sMaxDesiredTextureMem = sMaxTotalTextureMem;
	const bool sys_low = isMemoryForTextureLow() || LLMemory::getMemoryPressureScale() <= 0.35f;
	static bool was_sys_low = false;
	if (sys_low && !was_sys_low)
	{
		sDesiredDiscardBias = llmax(sDesiredDiscardBias, 1.5f);
	}
	was_sys_low = sys_low;
	if (sBoundTextureMemory >= sMaxBoundTextureMemory ||
		sTotalTextureMemory >= sMaxTotalTextureMem)
	{
		sMaxDesiredTextureMem = llmin(F64Bytes(sMaxDesiredTextureMem) * 0.75f, F64Bytes(gMaxVideoRam));
		if (sEvaluationTimer.getElapsedTimeF32() > discard_delta_time)
		{
			sDesiredDiscardBias += discard_bias_delta;
			sEvaluationTimer.reset();
		}
	}
	else if (sEvaluationTimer.getElapsedTimeF32() > discard_delta_time && sys_low)
	{
		sDesiredDiscardBias += discard_bias_delta;
		sEvaluationTimer.reset();
	}
	else if (sDesiredDiscardBias > 0.0f &&
			 sBoundTextureMemory < sMaxBoundTextureMemory * texmem_lower_bound_scale &&
			 sTotalTextureMemory < sMaxTotalTextureMem * texmem_lower_bound_scale
			 && !sys_low)
	{
		if (sEvaluationTimer.getElapsedTimeF32() > discard_delta_time)
		{
			sDesiredDiscardBias -= discard_bias_delta;
			sEvaluationTimer.reset();
		}
	}
	sDesiredDiscardBias = llclamp(sDesiredDiscardBias, desired_discard_bias_min, 4.f);
	F32 camera_moving_speed = LLViewerCamera::getInstance()->getAverageSpeed();
	F32 camera_angular_speed = LLViewerCamera::getInstance()->getAverageAngularSpeed();
	sCameraMovingBias = llmax(0.2f * camera_moving_speed, 2.0f * camera_angular_speed - 1);
	sCameraMovingDiscardBias = sCameraMovingBias;
	LLViewerTexture::sFreezeImageScalingDown = (sBoundTextureMemory < 0.75f * sMaxBoundTextureMemory * texmem_middle_bound_scale) &&
				(sTotalTextureMemory < 0.75f * sMaxTotalTextureMem * texmem_middle_bound_scale);
}
const U32 LLViewerTexture::sCurrentFileVersion = 1;
LLViewerTexture::LLViewerTexture(BOOL usemipmaps, bool allow_compression) :
	LLGLTexture(usemipmaps, allow_compression)
{
	init(true);
	mID.generate();
	sImageCount++;
}
LLViewerTexture::LLViewerTexture(const LLUUID& id, BOOL usemipmaps, bool allow_compression) :
	LLGLTexture(usemipmaps, allow_compression),
	mID(id)
{
	init(true);
	sImageCount++;
}
LLViewerTexture::LLViewerTexture(const U32 width, const U32 height, const U8 components, BOOL usemipmaps, bool allow_compression)  :
	LLGLTexture(width, height, components, usemipmaps, allow_compression)
{
	init(true);
	mID.generate();
	sImageCount++;
}
LLViewerTexture::LLViewerTexture(const LLImageRaw* raw, BOOL usemipmaps, bool allow_compression) :
	LLGLTexture(raw, usemipmaps, allow_compression)
{
	init(true);
	mID.generate();
	sImageCount++;
}
LLViewerTexture::~LLViewerTexture()
{
	cleanup();
	sImageCount--;
}
void LLViewerTexture::init(bool firstinit)
{
	mSelectedTime = 0.f;
	mMaxVirtualSize = 0.f;
	mNeedsGLTexture = FALSE;
	mMaxVirtualSizeResetInterval = 1;
	mMaxVirtualSizeResetCounter = mMaxVirtualSizeResetInterval;
	mAdditionalDecodePriority = 0.f;
	mParcelMedia = NULL;
	memset(&mNumVolumes, 0, sizeof(U32)* LLRender::NUM_VOLUME_TEXTURE_CHANNELS);
	mFaceList[LLRender::DIFFUSE_MAP].clear();
	mFaceList[LLRender::NORMAL_MAP].clear();
	mFaceList[LLRender::SPECULAR_MAP].clear();
	mFaceList[LLRender::EMISSIVE_MAP].clear();
	mNumFaces[LLRender::DIFFUSE_MAP] =
	mNumFaces[LLRender::NORMAL_MAP] =
	mNumFaces[LLRender::SPECULAR_MAP] =
	mNumFaces[LLRender::EMISSIVE_MAP] = 0;
	mVolumeList[LLRender::LIGHT_TEX].clear();
	mVolumeList[LLRender::SCULPT_TEX].clear();
}
S8 LLViewerTexture::getType() const
{
	return LLViewerTexture::LOCAL_TEXTURE;
}
void LLViewerTexture::cleanup()
{
	notifyAboutMissingAsset();
	mFaceList[LLRender::DIFFUSE_MAP].clear();
	mFaceList[LLRender::NORMAL_MAP].clear();
	mFaceList[LLRender::SPECULAR_MAP].clear();
	mFaceList[LLRender::EMISSIVE_MAP].clear();
	mVolumeList[LLRender::LIGHT_TEX].clear();
	mVolumeList[LLRender::SCULPT_TEX].clear();
}
void LLViewerTexture::notifyAboutCreatingTexture()
{
	for(U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
	{
		for(U32 f = 0; f < mNumFaces[ch]; f++)
		{
			mFaceList[ch][f]->notifyAboutCreatingTexture(this);
		}
	}
}
void LLViewerTexture::notifyAboutMissingAsset()
{
	for(U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
	{
		for(U32 f = 0; f < mNumFaces[ch]; f++)
		{
			mFaceList[ch][f]->notifyAboutMissingAsset(this);
		}
	}
}
void LLViewerTexture::dump()
{
	LLGLTexture::dump();
	LL_INFOS() << "LLViewerTexture"
			<< " mID " << mID
			<< LL_ENDL;
}
void LLViewerTexture::setBoostLevel(S32 level)
{
	if(mBoostLevel != level)
	{
		mBoostLevel = level;
		if(mBoostLevel != LLViewerTexture::BOOST_NONE &&
			mBoostLevel != LLViewerTexture::BOOST_ALM &&
			mBoostLevel != LLViewerTexture::BOOST_SELECTED &&
			mBoostLevel != LLViewerTexture::BOOST_ICON)
		{
			setNoDelete();
		}
	}
	if (mBoostLevel == LLViewerTexture::BOOST_SELECTED)
	{
		mSelectedTime = gFrameTimeSeconds;
	}
}
bool LLViewerTexture::isActiveFetching()
{
	return false;
}
bool LLViewerTexture::bindDefaultImage(S32 stage)
{
	if (stage < 0) return false;
	bool res = true;
	if (LLViewerFetchedTexture::sDefaultImagep.notNull() && (this != LLViewerFetchedTexture::sDefaultImagep.get()))
	{
		res = gGL.getTexUnit(stage)->bind(LLViewerFetchedTexture::sDefaultImagep);
	}
	if (!res && LLViewerTexture::sNullImagep.notNull() && (this != LLViewerTexture::sNullImagep))
	{
		res = gGL.getTexUnit(stage)->bind(LLViewerTexture::sNullImagep);
	}
	if (!res)
	{
		LL_WARNS() << "LLViewerTexture::bindDefaultImage failed." << LL_ENDL;
	}
	stop_glerror();
	switchToCachedImage();
#if 0
	LLTexturePipelineTester* tester = (LLTexturePipelineTester*)LLMetricPerformanceTesterBasic::getTester(sTesterName);
	if (tester)
	{
		tester->updateGrayTextureBinding();
	}
#endif
	return res;
}
BOOL LLViewerTexture::isMissingAsset()const
{
	return FALSE;
}
void LLViewerTexture::forceImmediateUpdate()
{
}
void LLViewerTexture::addTextureStats(F32 virtual_size, BOOL needs_gltexture) const
{
	if(needs_gltexture)
	{
		mNeedsGLTexture = TRUE;
	}
	virtual_size *= sTexelPixelRatio;
	if(!mMaxVirtualSizeResetCounter)
	{
		resetMaxVirtualSizeResetCounter();
		mMaxVirtualSize = virtual_size;
		mAdditionalDecodePriority = 0.f;
		mNeedsGLTexture = needs_gltexture;
	}
	else if (virtual_size > mMaxVirtualSize)
	{
		mMaxVirtualSize = virtual_size;
	}
}
void LLViewerTexture::resetTextureStats()
{
	mMaxVirtualSize = 0.0f;
	mAdditionalDecodePriority = 0.f;
	mMaxVirtualSizeResetCounter = 0;
}
F32 LLViewerTexture::getMaxVirtualSize()
{
	return mMaxVirtualSize;
}
void LLViewerTexture::setKnownDrawSize(S32 width, S32 height)
{
}
void LLViewerTexture::addFace(U32 ch, LLFace* facep)
{
	llassert(ch < LLRender::NUM_TEXTURE_CHANNELS);
	if(mNumFaces[ch] >= mFaceList[ch].size())
	{
		mFaceList[ch].resize(2 * mNumFaces[ch] + 1);
	}
	mFaceList[ch][mNumFaces[ch]] = facep;
	facep->setIndexInTex(ch, mNumFaces[ch]);
	mNumFaces[ch]++;
	mLastFaceListUpdateTimer.reset();
}
void LLViewerTexture::removeFace(U32 ch, LLFace* facep)
{
	if (ch >= LLRender::NUM_TEXTURE_CHANNELS)
	{
		LL_ERRS() << ch << " >= LLRender::NUM_TEXTURE_CHANNELS!!!" << LL_ENDL;
		return;
	}
	if(mNumFaces[ch] > 1)
	{
		S32 index = facep->getIndexInTex(ch);
		llassert(index < (S32)mFaceList[ch].size());
		llassert(index < (S32)mNumFaces[ch]);
		mFaceList[ch][index] = mFaceList[ch][--mNumFaces[ch]];
		mFaceList[ch][index]->setIndexInTex(ch, index);
	}
	else
	{
		mFaceList[ch].clear();
		mNumFaces[ch] = 0;
	}
	mLastFaceListUpdateTimer.reset();
}
S32 LLViewerTexture::getTotalNumFaces() const
{
	S32 ret = 0;
	for (U32 i = 0; i < LLRender::NUM_TEXTURE_CHANNELS; ++i)
	{
		ret += mNumFaces[i];
	}
	return ret;
}
S32 LLViewerTexture::getNumFaces(U32 ch) const
{
	llassert(ch < LLRender::NUM_TEXTURE_CHANNELS);
	return mNumFaces[ch];
}
void LLViewerTexture::addVolume(U32 ch, LLVOVolume* volumep)
{
	if (mNumVolumes[ch] >= mVolumeList[ch].size())
	{
		mVolumeList[ch].resize(2 * mNumVolumes[ch] + 1);
	}
	mVolumeList[ch][mNumVolumes[ch]] = volumep;
	volumep->setIndexInTex(ch, mNumVolumes[ch]);
	mNumVolumes[ch]++;
	mLastVolumeListUpdateTimer.reset();
}
void LLViewerTexture::removeVolume(U32 ch, LLVOVolume* volumep)
{
	if (mNumVolumes[ch] > 1)
	{
		S32 index = volumep->getIndexInTex(ch);
		llassert(index < (S32)mVolumeList[ch].size());
		llassert(index < (S32)mNumVolumes[ch]);
		mVolumeList[ch][index] = mVolumeList[ch][--mNumVolumes[ch]];
		mVolumeList[ch][index]->setIndexInTex(ch, index);
	}
	else
	{
		mVolumeList[ch].clear();
		mNumVolumes[ch] = 0;
	}
	mLastVolumeListUpdateTimer.reset();
}
S32 LLViewerTexture::getNumVolumes(U32 ch) const
{
	return mNumVolumes[ch];
}
void LLViewerTexture::reorganizeFaceList()
{
	static const F32 MAX_WAIT_TIME = 20.f;
	static const U32 MAX_EXTRA_BUFFER_SIZE = 4;
	if(mLastFaceListUpdateTimer.getElapsedTimeF32() < MAX_WAIT_TIME)
	{
		return;
	}
	for (U32 i = 0; i < LLRender::NUM_TEXTURE_CHANNELS; ++i)
	{
		if(mNumFaces[i] + MAX_EXTRA_BUFFER_SIZE > mFaceList[i].size())
		{
			return;
		}
		mFaceList[i].erase(mFaceList[i].begin() + mNumFaces[i], mFaceList[i].end());
	}
	mLastFaceListUpdateTimer.reset();
}
void LLViewerTexture::reorganizeVolumeList()
{
	static const F32 MAX_WAIT_TIME = 20.f;
	static const U32 MAX_EXTRA_BUFFER_SIZE = 4;
	for (U32 i = 0; i < LLRender::NUM_VOLUME_TEXTURE_CHANNELS; ++i)
	{
		if (mNumVolumes[i] + MAX_EXTRA_BUFFER_SIZE > mVolumeList[i].size())
		{
			return;
		}
	}
	if(mLastVolumeListUpdateTimer.getElapsedTimeF32() < MAX_WAIT_TIME)
	{
		return;
	}
	mLastVolumeListUpdateTimer.reset();
	for (U32 i = 0; i < LLRender::NUM_VOLUME_TEXTURE_CHANNELS; ++i)
	{
		mVolumeList[i].erase(mVolumeList[i].begin() + mNumVolumes[i], mVolumeList[i].end());
	}
}
void LLViewerTexture::switchToCachedImage()
{
}
void LLViewerTexture::setCachedRawImage(S32 discard_level, LLImageRaw* imageraw)
{
}
BOOL LLViewerTexture::isLargeImage()
{
	return  (S32)mTexelsPerImage > LLViewerTexture::sMinLargeImageSize;
}
void LLViewerTexture::updateBindStatsForTester()
{
#if 0
	LLTexturePipelineTester* tester = (LLTexturePipelineTester*)LLMetricPerformanceTesterBasic::getTester(sTesterName);
	if (tester)
	{
		tester->updateTextureBindingStats(this);
	}
#endif
}
const std::string& fttype_to_string(const FTType& fttype)
{
	static const std::string ftt_unknown("FTT_UNKNOWN");
	static const std::string ftt_default("FTT_DEFAULT");
	static const std::string ftt_server_bake("FTT_SERVER_BAKE");
	static const std::string ftt_host_bake("FTT_HOST_BAKE");
	static const std::string ftt_map_tile("FTT_MAP_TILE");
	static const std::string ftt_local_file("FTT_LOCAL_FILE");
	static const std::string ftt_error("FTT_ERROR");
	switch(fttype)
	{
		case FTT_UNKNOWN: return ftt_unknown; break;
		case FTT_DEFAULT: return ftt_default; break;
		case FTT_SERVER_BAKE: return ftt_server_bake; break;
		case FTT_HOST_BAKE: return ftt_host_bake; break;
		case FTT_MAP_TILE: return ftt_map_tile; break;
		case FTT_LOCAL_FILE: return ftt_local_file; break;
	}
	return ftt_error;
}
LLViewerFetchedTexture::LLViewerFetchedTexture(const LLUUID& id, FTType f_type, const LLHost& host, BOOL usemipmaps)
	: LLViewerTexture(id, usemipmaps, f_type == FTT_DEFAULT || f_type == FTT_MAP_TILE),
	mTargetHost(host), mFTType(f_type)
{
	init(TRUE);
	if (mFTType == FTT_HOST_BAKE)
	{
		LL_WARNS() << "Unsupported fetch type " << mFTType << LL_ENDL;
	}
	generateGLTexture();
	mGLTexturep->setNeedsAlphaAndPickMask(TRUE);
}
LLViewerFetchedTexture::LLViewerFetchedTexture(const LLImageRaw* raw, FTType f_type, BOOL usemipmaps)
	: LLViewerTexture(raw, usemipmaps, f_type == FTT_DEFAULT || f_type == FTT_MAP_TILE),
	mFTType(f_type)
{
	init(TRUE);
	mGLTexturep->setNeedsAlphaAndPickMask(TRUE);
}
LLViewerFetchedTexture::LLViewerFetchedTexture(const std::string& url, FTType f_type, const LLUUID& id, BOOL usemipmaps)
	: LLViewerTexture(id, usemipmaps, f_type == FTT_DEFAULT || f_type == FTT_MAP_TILE),
	mUrl(url), mFTType(f_type)
{
	init(TRUE);
	generateGLTexture();
	mGLTexturep->setNeedsAlphaAndPickMask(TRUE);
}
void LLViewerFetchedTexture::init(bool firstinit)
{
	mOrigWidth = 0;
	mOrigHeight = 0;
	mHasAux = FALSE;
	mNeedsAux = FALSE;
	mRequestedDiscardLevel = -1;
	mRequestedDownloadPriority = 0.f;
	mFullyLoaded = FALSE;
	mCanUseHTTP = true;
	mDesiredDiscardLevel = MAX_DISCARD_LEVEL + 1;
	mMinDesiredDiscardLevel = MAX_DISCARD_LEVEL + 1;
	mDecodingAux = FALSE;
	mKnownDrawWidth = 0;
	mKnownDrawHeight = 0;
	mKnownDrawSizeChanged = FALSE;
	if (firstinit)
	{
		mDecodePriority = 0.f;
		mInImageList = 0;
	}
	mIsMissingAsset = FALSE;
	mLoadedCallbackDesiredDiscardLevel = S8_MAX;
	mPauseLoadedCallBacks = FALSE;
	mNeedsCreateTexture = FALSE;
	mInFastCacheList = false;
	mIsRawImageValid = FALSE;
	mRawDiscardLevel = INVALID_DISCARD_LEVEL;
	mMinDiscardLevel = 0;
	mNoFinerLevel = false;
	mAllynScaleDown = false;
	mAllynHeldDown = false;
	mAllynHeldDownTime = 0.f;
	mHasFetcher = FALSE;
	mIsFetching = FALSE;
	mFetchState = 0;
	mFetchPriority = 0;
	mDownloadProgress = 0.f;
	mFetchDeltaTime = 999999.f;
	mRequestDeltaTime = 0.f;
	mForSculpt = FALSE;
	mIsFetched = FALSE;
	if(!firstinit && mCachedRawImage.notNull())
		mCachedRawImage->setInCache(false);
	mCachedRawImage = NULL;
	mCachedRawDiscardLevel = -1;
	mCachedRawImageReady = FALSE;
	mSavedRawImage = NULL;
	mForceToSaveRawImage  = FALSE;
	mSaveRawImage = FALSE;
	mSavedRawDiscardLevel = -1;
	mDesiredSavedRawDiscardLevel = -1;
	mLastReferencedSavedRawImageTime = 0.0f;
	mKeptSavedRawImageTime = 0.f;
	mLastCallBackActiveTime = 0.f;
	mForceCallbackFetch = FALSE;
}
LLViewerFetchedTexture::~LLViewerFetchedTexture()
{
	if (mHasFetcher && LLAppViewer::getTextureFetch())
	{
		LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
	}
	cleanup();
}
S8 LLViewerFetchedTexture::getType() const
{
	return LLViewerTexture::FETCHED_TEXTURE;
}
FTType LLViewerFetchedTexture::getFTType() const
{
	return mFTType;
}
void LLViewerFetchedTexture::cleanup()
{
	for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
		iter != mLoadedCallbackList.end(); )
	{
		LLLoadedCallbackEntry *entryp = *iter++;
		entryp->mCallback( FALSE, this, NULL, NULL, 0, TRUE, entryp->mUserData );
		entryp->removeTexture(this);
		delete entryp;
	}
	mLoadedCallbackList.clear();
	mNeedsAux = FALSE;
	destroyRawImage();
	if(mCachedRawImage.notNull())
		mCachedRawImage->setInCache(false);
	mCachedRawImage = NULL;
	mCachedRawDiscardLevel = -1;
	mCachedRawImageReady = FALSE;
	mSavedRawImage = NULL;
	mSavedRawDiscardLevel = -1;
}
void LLViewerFetchedTexture::forceRefetch()
{
	bool needs_aux = mNeedsAux;
	bool save_raw = mForceToSaveRawImage;
	S32 raw_discard = mDesiredSavedRawDiscardLevel;
	F32 raw_time = mKeptSavedRawImageTime;
	callback_list_t callback_list = mLoadedCallbackList;
	mLoadedCallbackList.clear();
	LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
	if(mGLTexturep)
		mGLTexturep->forceToInvalidateGLTexture();
	init(false);
	mRawImage = NULL;
	mAuxRawImage = NULL;
	if(save_raw)
		forceToSaveRawImage(raw_discard,raw_time);
	for(callback_list_t::iterator iter = callback_list.begin();
			iter != callback_list.end(); ++iter)
	{
		LLLoadedCallbackEntry *entryp = *iter;
		setLoadedCallback(entryp->mCallback,entryp->mDesiredDiscard,entryp->mNeedsImageRaw,needs_aux,entryp->mUserData,entryp->mSourceCallbackList,entryp->mPaused);
	}
}
void LLViewerFetchedTexture::setForSculpt()
{
	static const S32 MAX_INTERVAL = 8;
	mForSculpt = TRUE;
	if(isForSculptOnly() && hasGLTexture() && !getBoundRecently())
	{
		destroyGLTexture();
		mTextureState = ACTIVE;
	}
	checkCachedRawSculptImage();
	setMaxVirtualSizeResetInterval(MAX_INTERVAL);
}
BOOL LLViewerFetchedTexture::isForSculptOnly() const
{
	return mForSculpt && !mNeedsGLTexture;
}
BOOL LLViewerFetchedTexture::isDeleted()
{
	return mTextureState == DELETED;
}
BOOL LLViewerFetchedTexture::isInactive()
{
	return mTextureState == INACTIVE;
}
BOOL LLViewerFetchedTexture::isDeletionCandidate()
{
	return mTextureState == DELETION_CANDIDATE;
}
void LLViewerFetchedTexture::setDeletionCandidate()
{
	if(mGLTexturep.notNull() && mGLTexturep->getTexName() && (mTextureState == INACTIVE))
	{
		mTextureState = DELETION_CANDIDATE;
	}
}
void LLViewerFetchedTexture::setInactive()
{
	if(mTextureState == ACTIVE && mGLTexturep.notNull() && mGLTexturep->getTexName() && !mGLTexturep->getBoundRecently())
	{
		mTextureState = INACTIVE;
	}
}
BOOL LLViewerFetchedTexture::isFullyLoaded() const
{
	return (mFullWidth != 0) && (mFullHeight != 0) && !mIsFetching && !mHasFetcher;
}
void LLViewerFetchedTexture::dump()
{
	LLViewerTexture::dump();
	LL_INFOS() << "Dump : " << mID
			<< ", mIsMissingAsset = " << (S32)mIsMissingAsset
			<< ", mFullWidth = " << (S32)mFullWidth
			<< ", mFullHeight = " << (S32)mFullHeight
			<< ", mOrigWidth = " << (S32)mOrigWidth
			<< ", mOrigHeight = " << (S32)mOrigHeight
			<< LL_ENDL;
	LL_INFOS() << "     : "
			<< " mFullyLoaded = " << (S32)mFullyLoaded
			<< ", mFetchState = " << (S32)mFetchState
			<< ", mFetchPriority = " << (S32)mFetchPriority
			<< ", mDownloadProgress = " << (F32)mDownloadProgress
			<< LL_ENDL;
	LL_INFOS() << "     : "
			<< " mHasFetcher = " << (S32)mHasFetcher
			<< ", mIsFetching = " << (S32)mIsFetching
			<< ", mIsFetched = " << (S32)mIsFetched
			<< ", mBoostLevel = " << (S32)mBoostLevel
			<< LL_ENDL;
}
void LLViewerFetchedTexture::destroyTexture()
{
	if (mNeedsCreateTexture)
	{
		return;
	}
	const bool over_budget = LLImageGL::sGlobalTextureMemory >= sMaxDesiredTextureMem * 0.95f;
	bool idle_unused = isDeletionCandidate()
		&& getTotalNumFaces() == 0
		&& !hasParcelMedia()
		&& mLoadedCallbackList.empty()
		&& !mHasFetcher
		&& !mIsFetching
		&& !getBoundRecently()
		&& mBoostLevel == (S32)LLGLTexture::BOOST_NONE;
	if (idle_unused)
	{
		for (U32 ch = 0; ch < LLRender::NUM_VOLUME_TEXTURE_CHANNELS; ++ch)
		{
			if (getNumVolumes(ch) > 0)
			{
				idle_unused = false;
				break;
			}
		}
	}
	if (!over_budget && !idle_unused)
	{
		return;
	}
	destroyGLTexture();
	mFullyLoaded = FALSE;
}
void LLViewerFetchedTexture::loadFromFastCache()
{
	if (!mInFastCacheList)
	{
		return;
	}
	mInFastCacheList = false;
	if (mRawImage.notNull() || mFTType == FTT_LOCAL_FILE)
	{
		return;
	}
	S32 discard = mRawDiscardLevel;
	LLPointer<LLImageRaw> cached = LLAppViewer::getTextureCache()->readFromFastCache(getID(), discard);
	if (cached.isNull())
	{
		return;
	}
	mRawImage = cached;
	mRawDiscardLevel = discard;
	mFullWidth = mRawImage->getWidth() << mRawDiscardLevel;
	mFullHeight = mRawImage->getHeight() << mRawDiscardLevel;
	setTexelsPerImage();
	if (mFullWidth > MAX_IMAGE_SIZE || mFullHeight > MAX_IMAGE_SIZE)
	{
		destroyRawImage();
		setIsMissingAsset();
		mRawDiscardLevel = INVALID_DISCARD_LEVEL;
		return;
	}
	mRequestedDiscardLevel = mDesiredDiscardLevel + 1;
	mIsRawImageValid = TRUE;
	addToCreateTexture();
}
void LLViewerFetchedTexture::addToCreateTexture()
{
	mAllynScaleDown = false;
	bool force_update = false;
	if (getComponents() != mRawImage->getComponents())
	{
		mComponents = mRawImage->getComponents();
		mGLTexturep->setComponents(mComponents);
		force_update = true;
		for (U32 j = 0; j < LLRender::NUM_TEXTURE_CHANNELS; ++j)
		{
			llassert(mNumFaces[j] <= mFaceList[j].size());
			for(U32 i = 0; i < mNumFaces[j]; i++)
			{
				mFaceList[j][i]->dirtyTexture();
			}
		}
		mCachedRawImageReady = FALSE;
		mCachedRawDiscardLevel = -1;
		if(mCachedRawImage.notNull())
			mCachedRawImage->setInCache(false);
		mCachedRawImage = NULL;
		mSavedRawDiscardLevel = -1;
		mSavedRawImage = NULL;
	}
	if(isForSculptOnly())
	{
		createGLTexture(mRawDiscardLevel, mRawImage, nullptr, FALSE);
		mNeedsCreateTexture = FALSE;
		destroyRawImage();
	}
	else if(!force_update && getDiscardLevel() > -1 && getDiscardLevel() <= mRawDiscardLevel)
	{
		mNeedsCreateTexture = FALSE;
		destroyRawImage();
		if (LLAppViewer::getTextureFetch())
		{
			LLAppViewer::getTextureFetch()->noteGpuSkip();
		}
	}
	else
	{
#if 1
		if(mRequestedDiscardLevel <= mDesiredDiscardLevel && !mForceToSaveRawImage)
		{
			S32 w = mFullWidth >> mRawDiscardLevel;
			S32 h = mFullHeight >> mRawDiscardLevel;
			if(w * h > LLViewerTexture::sMinLargeImageSize)
			{
				S32 d_level = llmin(mRequestedDiscardLevel, (S32)mDesiredDiscardLevel) - mRawDiscardLevel;
				if(d_level > 0)
				{
					S32 i = 0;
					while((d_level > 0) && ((w >> i) * (h >> i) > LLViewerTexture::sMinLargeImageSize))
					{
						i++;
						d_level--;
					}
					if(i > 0)
					{
						mRawDiscardLevel += i;
						if(mRawDiscardLevel >= getDiscardLevel() && getDiscardLevel() >= 0)
						{
							mRawDiscardLevel -= i;
							mNeedsCreateTexture = FALSE;
							destroyRawImage();
							return;
						}
						mRawImage = mRawImage->duplicate();
						mRawImage->scale(w >> i, h >> i);
					}
				}
			}
		}
#endif
		mNeedsCreateTexture = TRUE;
		gTextureList.mCreateTextureList.insert(this);
	}
	return;
}
S64 LLViewerFetchedTexture::allynRawBytes() const
{
	return mRawImage.notNull() ? (S64)mRawImage->getDataSize() : 0;
}
bool LLViewerFetchedTexture::cancelStaleCreate()
{
	if (mBoostLevel >= LLGLTexture::BOOST_SCULPTED || mAllynScaleDown)
	{
		return false;
	}
	if (getDiscardLevel() < 0 || !mNeedsCreateTexture || mRawImage.isNull() || !mIsRawImageValid || mRawDiscardLevel < 0)
	{
		return false;
	}
	if (needsToSaveRawImage() || hasCallbacks())
	{
		return false;
	}
	if (mDesiredDiscardLevel < mRawDiscardLevel + 2)
	{
		return false;
	}
	if (LLAppViewer::getTextureFetch())
	{
		LLAppViewer::getTextureFetch()->revokeDiscardedRaw(getID(), mRawDiscardLevel, getDiscardLevel());
	}
	destroyRawImage();
	mNeedsCreateTexture = FALSE;
	if (LLAppViewer::getTextureFetch())
	{
		LLAppViewer::getTextureFetch()->noteGpuSkip();
	}
	return true;
}
BOOL LLViewerFetchedTexture::createTexture(LLImageGL::GLTextureName* usename)
{
	const bool scale_down = mAllynScaleDown;
	mAllynScaleDown = false;
	if (!mNeedsCreateTexture)
	{
		destroyRawImage();
		return FALSE;
	}
	mNeedsCreateTexture = FALSE;
	if (mRawImage.isNull())
	{
		LL_WARNS() << "LLViewerTexture trying to create texture with no Raw Image" << LL_ENDL;
		return FALSE;
	}
	if (!scale_down
		&& getDiscardLevel() >= 0
		&& mRawDiscardLevel > getDiscardLevel()
		&& mRawImage->getComponents() == getComponents())
	{
		destroyRawImage();
		if (LLAppViewer::getTextureFetch())
		{
			LLAppViewer::getTextureFetch()->noteGpuSkip();
		}
		return FALSE;
	}
	BOOL res = TRUE;
	if (mUrl.compare(0, 7, "file://") == 0)
	{
		if (!(mBoostLevel == BOOST_UI && mOrigWidth > 0 && mOrigHeight > 0))
		{
			mOrigWidth = mRawImage->getWidth();
			mOrigHeight = mRawImage->getHeight();
		}
		if (mBoostLevel == BOOST_PREVIEW)
		{
			mRawImage->biasedScaleToPowerOfTwo(1024);
		}
		else
		{
			mRawImage->expandToPowerOfTwo(MAX_IMAGE_SIZE, FALSE);
		}
		mFullWidth = mRawImage->getWidth();
		mFullHeight = mRawImage->getHeight();
		setTexelsPerImage();
	}
	else
	{
		mOrigWidth = mFullWidth;
		mOrigHeight = mFullHeight;
	}
	if (!mRawImage->mComment.empty())
	{
		std::string comment = mRawImage->getComment();
		mComment['K'] = comment;
		size_t position = 0;
		size_t length = comment.length();
		while (position < length)
		{
			std::size_t equals_position = comment.find('=', position);
			if (equals_position != std::string::npos)
			{
				S8 type = comment.at(equals_position - 1);
				position = comment.find('&', position);
				if (position != std::string::npos)
				{
					mComment[type] = comment.substr(equals_position + 1, position - (equals_position + 1));
					position++;
				}
				else
				{
					mComment[type] = comment.substr(equals_position + 1, length - (equals_position + 1));
				}
			}
			else
			{
				position = equals_position;
			}
		}
	}
	bool size_okay = true;
	S32 discard_level = mRawDiscardLevel;
	if (mRawDiscardLevel < 0)
	{
		LL_DEBUGS() << "Negative raw discard level when creating image: " << mRawDiscardLevel << LL_ENDL;
		discard_level = 0;
	}
	U32 raw_width = mRawImage->getWidth() << discard_level;
	U32 raw_height = mRawImage->getHeight() << discard_level;
	if( raw_width > MAX_IMAGE_SIZE || raw_height > MAX_IMAGE_SIZE )
	{
		LL_INFOS() << "Width or height is greater than " << MAX_IMAGE_SIZE << ": (" << raw_width << "," << raw_height << ")" << LL_ENDL;
		size_okay = false;
	}
	if (!LLImageGL::checkSize(mRawImage->getWidth(), mRawImage->getHeight()))
	{
		LL_INFOS() << "Non power of two width or height: (" << mRawImage->getWidth() << "," << mRawImage->getHeight() << ")" << LL_ENDL;
		size_okay = false;
	}
	if( !size_okay )
	{
		LL_WARNS() << "!size_ok, setting as missing" << LL_ENDL;
		setIsMissingAsset();
		destroyRawImage();
		return FALSE;
	}
	res = mGLTexturep->createGLTexture(mRawDiscardLevel, mRawImage, usename, TRUE, mBoostLevel);
	if (LLAppViewer::getTextureFetch())
	{
		LLAppViewer::getTextureFetch()->noteGpuReplace();
		LLAppViewer::getTextureFetch()->noteUploadedDiscard(getID(), mRawDiscardLevel);
	}
	if (scale_down && res)
	{
		mAllynHeldDown = true;
		mAllynHeldDownTime = sCurrentTime;
	}
	notifyAboutCreatingTexture();
	setActive();
	if (!needsToSaveRawImage())
	{
		mNeedsAux = FALSE;
		destroyRawImage();
	}
	if (res
		&& mBoostLevel == BOOST_UI
		&& mUrl.compare(0, 7, "file://") == 0
		&& !needsToSaveRawImage())
	{
		doLoadedCallbacks();
	}
	return res;
}
void LLViewerFetchedTexture::setKnownDrawSize(S32 width, S32 height)
{
	if(mKnownDrawWidth < width || mKnownDrawHeight < height)
	{
		mKnownDrawWidth = llmax(mKnownDrawWidth, width);
		mKnownDrawHeight = llmax(mKnownDrawHeight, height);
		mKnownDrawSizeChanged = TRUE;
		mFullyLoaded = FALSE;
	}
	addTextureStats((F32)(mKnownDrawWidth * mKnownDrawHeight));
}
void LLViewerFetchedTexture::processTextureStats()
{
	if (mFullyLoaded && getDiscardLevel() < 0)
	{
		mFullyLoaded = FALSE;
	}
	if(mFullyLoaded)
	{
		if(mDesiredDiscardLevel > mMinDesiredDiscardLevel)
		{
			mDesiredDiscardLevel = llmin(mDesiredDiscardLevel, mMinDesiredDiscardLevel);
			mFullyLoaded = FALSE;
		}
	}
	else
	{
		updateVirtualSize();
		static LLCachedControl<bool> textures_fullres(gSavedSettings,"TextureLoadFullRes", false);
		if (textures_fullres)
		{
			mDesiredDiscardLevel = 0;
		}
		else if (!LLPipeline::sRenderDeferred && mBoostLevel == LLGLTexture::BOOST_ALM)
		{
			mDesiredDiscardLevel = MAX_DISCARD_LEVEL + 1;
		}
		else if (mDontDiscard && mBoostLevel == LLGLTexture::BOOST_ICON)
		{
			if (mFullWidth > MAX_IMAGE_SIZE_DEFAULT || mFullHeight > MAX_IMAGE_SIZE_DEFAULT)
			{
				mDesiredDiscardLevel = 1;
			}
			else
			{
				mDesiredDiscardLevel = 0;
			}
		}
		else if(!mFullWidth || !mFullHeight)
		{
			mDesiredDiscardLevel = 	llmin(getMaxDiscardLevel(), (S32)mLoadedCallbackDesiredDiscardLevel);
		}
		else
		{
			U32 desired_size = MAX_IMAGE_SIZE_DEFAULT;
			if (mBoostLevel >= LLGLTexture::BOOST_HIGH)
			{
				desired_size = (U32)MAX_IMAGE_SIZE;
			}
			if (mMaxVirtualSize > 1.f
				&& mBoostLevel != LLGLTexture::BOOST_UI
				&& mBoostLevel != LLGLTexture::BOOST_ICON
				&& mBoostLevel != LLGLTexture::BOOST_PREVIEW)
			{
				S32 discard = LLImageJ2C::discardLevelForExtent(llmax(mFullWidth, mFullHeight), sqrtf(mMaxVirtualSize));
				if ((U32)mFullWidth > desired_size || (U32)mFullHeight > desired_size)
				{
					if (discard < 1)
					{
						discard = 1;
					}
				}
				discard = llmin(discard, (S32)mMinDesiredDiscardLevel);
				if (mLoadedCallbackDesiredDiscardLevel <= getMaxDiscardLevel()
					&& mLoadedCallbackDesiredDiscardLevel < discard)
				{
					discard = mLoadedCallbackDesiredDiscardLevel;
				}
				mDesiredDiscardLevel = (S8)llclamp(discard, 0, (S32)getMaxDiscardLevel());
			}
			else if(!mKnownDrawWidth || !mKnownDrawHeight || mFullWidth <= mKnownDrawWidth || mFullHeight <= mKnownDrawHeight)
			{
				if ((U32)mFullWidth > desired_size || (U32)mFullHeight > desired_size)
				{
					mDesiredDiscardLevel = 1;
				}
				else
				{
					mDesiredDiscardLevel = 0;
				}
			}
			else if(mKnownDrawSizeChanged)
			{
				mDesiredDiscardLevel = (S8)llmin(log((F32)mFullWidth / mKnownDrawWidth) / log_2,
													 log((F32)mFullHeight / mKnownDrawHeight) / log_2);
				mDesiredDiscardLevel = 	llclamp(mDesiredDiscardLevel, (S8)0, (S8)getMaxDiscardLevel());
				mDesiredDiscardLevel = llmin(mDesiredDiscardLevel, mMinDesiredDiscardLevel);
			}
			mKnownDrawSizeChanged = FALSE;
			if(getDiscardLevel() >= 0 && (getDiscardLevel() <= mDesiredDiscardLevel))
			{
				mFullyLoaded = TRUE;
			}
		}
	}
	S32 shown = getDiscardLevel();
	if (shown >= 0 && mDesiredDiscardLevel > shown && mBoostLevel < LLGLTexture::BOOST_SCULPTED && mDesiredDiscardLevel < shown + 2)
	{
		mDesiredDiscardLevel = (S8)shown;
	}
	if (shown >= 0 && mDesiredDiscardLevel < shown)
	{
		mFullyLoaded = FALSE;
	}
	if(mForceToSaveRawImage && mDesiredSavedRawDiscardLevel >= 0)
	{
		mDesiredDiscardLevel = llmin(mDesiredDiscardLevel, (S8)mDesiredSavedRawDiscardLevel);
		if(getDiscardLevel() < 0 || getDiscardLevel() > mDesiredDiscardLevel)
		{
			mFullyLoaded = FALSE;
		}
	}
}
const F32 MAX_PRIORITY_PIXEL                         = 999.f;
const F32 PRIORITY_BOOST_LEVEL_FACTOR                = 1000.f;
const F32 PRIORITY_DELTA_DISCARD_LEVEL_FACTOR        = 100000.f;
const S32 MAX_DELTA_DISCARD_LEVEL_FOR_PRIORITY       = 4;
const F32 PRIORITY_ADDITIONAL_FACTOR                 = 1000000.f;
const S32 MAX_ADDITIONAL_LEVEL_FOR_PRIORITY          = 8;
const F32 PRIORITY_BOOST_HIGH_FACTOR                 = 10000000.f;
F32 LLViewerFetchedTexture::calcDecodePriority()
{
#ifndef LL_RELEASE_FOR_DOWNLOAD
	if (mID == LLAppViewer::getTextureFetch()->mDebugID)
	{
		LLAppViewer::getTextureFetch()->mDebugCount++;
	}
#endif
	if (mNeedsCreateTexture)
	{
		return mDecodePriority;
	}
	if(mFullyLoaded && !mForceToSaveRawImage)
	{
		if (getDiscardLevel() >= 0)
		{
			return -1.0f;
		}
		mFullyLoaded = FALSE;
	}
	S32 cur_discard = getCurrentDiscardLevelForFetching();
	bool have_all_data = (cur_discard >= 0 && (cur_discard <= mDesiredDiscardLevel));
	F32 pixel_priority = (F32) sqrt(mMaxVirtualSize);
	F32 priority = 0.f;
	if (mIsMissingAsset)
	{
		priority = 0.0f;
	}
	else if(mDesiredDiscardLevel >= cur_discard && cur_discard > -1)
	{
		priority = -2.0f;
	}
	else if(mCachedRawDiscardLevel > -1 && mDesiredDiscardLevel >= mCachedRawDiscardLevel)
	{
		priority = -3.0f;
	}
	else if (mDesiredDiscardLevel > getMaxDiscardLevel())
	{
		priority = -4.0f;
	}
	else if ((mBoostLevel == LLGLTexture::BOOST_UI || mBoostLevel == LLGLTexture::BOOST_ICON || mBoostLevel == LLGLTexture::BOOST_PREVIEW) && !have_all_data)
	{
		priority = maxDecodePriority();
	}
	else if (pixel_priority < 0.001f && !have_all_data)
	{
		if (mBoostLevel == LLGLTexture::BOOST_AVATAR_BAKED
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR_BAKED_SELF
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR_SELF)
		{
			setAdditionalDecodePriority(mBoostLevel >= LLGLTexture::BOOST_AVATAR_BAKED_SELF ? 0.75f : 0.5f);
			priority = PRIORITY_DELTA_DISCARD_LEVEL_FACTOR;
		}
		else if (mBoostLevel >= BOOST_HIGH)
		{
			priority = 1.f;
		}
		else
		{
			priority = -5.f;
		}
	}
	else if (cur_discard < 0)
	{
		static const F64 log_2 = log(2.0);
		F32 desired = (F32)(log(32.0/pixel_priority) / log_2);
		S32 ddiscard = MAX_DISCARD_LEVEL - (S32)desired;
		ddiscard = llclamp(ddiscard, 0, MAX_DELTA_DISCARD_LEVEL_FOR_PRIORITY);
		priority = (ddiscard + 1) * PRIORITY_DELTA_DISCARD_LEVEL_FACTOR;
		setAdditionalDecodePriority(0.1f);
	}
	else if ((mMinDiscardLevel > 0) && (cur_discard <= mMinDiscardLevel))
	{
		priority = -6.0f;
	}
	else
	{
		S32 desired_discard = mDesiredDiscardLevel;
		if (!isJustBound() && mCachedRawImageReady)
		{
			if(mBoostLevel < BOOST_HIGH)
			{
				desired_discard += 2;
			}
			else
			{
				desired_discard = cur_discard;
			}
		}
		S32 ddiscard = cur_discard - desired_discard;
		ddiscard = llclamp(ddiscard, -1, MAX_DELTA_DISCARD_LEVEL_FOR_PRIORITY);
		priority = (ddiscard + 1) * PRIORITY_DELTA_DISCARD_LEVEL_FACTOR;
	}
	if (priority > 0.0f)
	{
		bool large_enough = mCachedRawImageReady && ((S32)mTexelsPerImage > sMinLargeImageSize);
		if(large_enough)
		{
			priority *= 0.5f;
		}
		pixel_priority = llclamp(pixel_priority, 0.0f, MAX_PRIORITY_PIXEL);
		priority += pixel_priority + PRIORITY_BOOST_LEVEL_FACTOR * mBoostLevel;
		if (mBoostLevel >= BOOST_HIGH)
		{
			if(mBoostLevel > BOOST_SUPER_HIGH)
			{
				priority += PRIORITY_BOOST_HIGH_FACTOR;
			}
			else if(mCachedRawImageReady)
			{
				setAdditionalDecodePriority(0.5f);
			}
			else
			{
				priority += PRIORITY_BOOST_HIGH_FACTOR;
			}
		}
		else if (mBoostLevel == BOOST_AVATAR_BAKED
			|| mBoostLevel == BOOST_AVATAR
			|| mBoostLevel == BOOST_AVATAR_BAKED_SELF
			|| mBoostLevel == BOOST_AVATAR_SELF)
		{
			if (!mCachedRawImageReady)
			{
				priority += PRIORITY_BOOST_HIGH_FACTOR * 0.5f;
			}
		}
		if(mAdditionalDecodePriority > 0.0f)
		{
			F32 additional = PRIORITY_ADDITIONAL_FACTOR * (1.0 + mAdditionalDecodePriority * MAX_ADDITIONAL_LEVEL_FOR_PRIORITY);
			if(large_enough)
			{
				additional *= 0.25f;
			}
			priority += additional;
		}
	}
	return priority;
}
F32 LLViewerFetchedTexture::maxDecodePriority()
{
	static const F32 max_priority = PRIORITY_BOOST_HIGH_FACTOR +
		PRIORITY_ADDITIONAL_FACTOR * (MAX_ADDITIONAL_LEVEL_FOR_PRIORITY + 1) +
		PRIORITY_DELTA_DISCARD_LEVEL_FACTOR * (MAX_DELTA_DISCARD_LEVEL_FOR_PRIORITY + 1) +
		PRIORITY_BOOST_LEVEL_FACTOR * (BOOST_MAX_LEVEL - 1) +
		MAX_PRIORITY_PIXEL + 1.0f;
	return max_priority;
}
void LLViewerFetchedTexture::setDecodePriority(F32 priority)
{
	llassert(!mInImageList);
	mDecodePriority = priority;
	if(mDecodePriority < F_ALMOST_ZERO)
	{
		mStopFetchingTimer.reset();
	}
}
void LLViewerFetchedTexture::setAdditionalDecodePriority(F32 priority)
{
	priority = llclamp(priority, 0.f, 1.f);
	if(mAdditionalDecodePriority < priority)
	{
		mAdditionalDecodePriority = priority;
	}
}
void LLViewerFetchedTexture::updateVirtualSize()
{
	if(!mMaxVirtualSizeResetCounter)
	{
		addTextureStats(0.f, FALSE);
	}
	for (U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
	{
		llassert(mNumFaces[ch] <= mFaceList[ch].size());
		for(U32 i = 0; i < mNumFaces[ch]; i++)
		{
			LLFace* facep = mFaceList[ch][i];
			if( facep )
			{
				LLDrawable* drawable = facep->getDrawable();
				if (drawable)
				{
					if(drawable->isRecentlyVisible() || (!hasGLTexture() && facep->getVirtualSize() > 10.f))
					{
					if ((getBoostLevel() == LLViewerTexture::BOOST_NONE || getBoostLevel() == LLViewerTexture::BOOST_ALM)
						&& drawable->getVObj()
						&& drawable->getVObj()->isSelected())
					{
						setBoostLevel(LLViewerTexture::BOOST_SELECTED);
						}
						addTextureStats(facep->getVirtualSize());
						setAdditionalDecodePriority(facep->getImportanceToCamera());
					}
				}
			}
		}
	}
	const F32 SELECTION_RESET_TIME = 10.f;
	if (getBoostLevel() ==  LLViewerTexture::BOOST_SELECTED &&
		gFrameTimeSeconds - mSelectedTime > SELECTION_RESET_TIME)
	{
		setBoostLevel(LLViewerTexture::BOOST_NONE);
	}
	if(mMaxVirtualSizeResetCounter > 0)
	{
		mMaxVirtualSizeResetCounter--;
	}
	reorganizeFaceList();
	reorganizeVolumeList();
}
S32 LLViewerFetchedTexture::getCurrentDiscardLevelForFetching()
{
	S32 current_discard = getDiscardLevel();
	if(mForceToSaveRawImage)
	{
		if(mSavedRawDiscardLevel < 0 || current_discard < 0)
		{
			current_discard = -1;
		}
		else
		{
			current_discard = llmax(current_discard, mSavedRawDiscardLevel);
		}
	}
	return current_discard;
}
bool LLViewerFetchedTexture::setDebugFetching(S32 debug_level)
{
	if(debug_level < 0)
	{
		mInDebug = FALSE;
		return false;
	}
	mInDebug = TRUE;
	mDesiredDiscardLevel = debug_level;
	return true;
}
bool LLViewerFetchedTexture::isActiveFetching()
{
	static LLCachedControl<bool> monitor_enabled(gSavedSettings,"DebugShowTextureInfo");
	return mFetchState > 7 && mFetchState < 10 && monitor_enabled;
}
bool LLViewerFetchedTexture::updateFetch()
{
	static LLCachedControl<bool> textures_decode_disabled(gSavedSettings,"TextureDecodeDisabled");
	if(textures_decode_disabled ||
	   (gUseWireframe && mBoostLevel < LLGLTexture::BOOST_AVATAR_BAKED_SELF))
	{
		return false;
	}
	mFetchState = 0;
	mFetchPriority = 0;
	mFetchDeltaTime = 999999.f;
	mRequestDeltaTime = 999999.f;
#ifndef LL_RELEASE_FOR_DOWNLOAD
	if (mID == LLAppViewer::getTextureFetch()->mDebugID)
	{
		LLAppViewer::getTextureFetch()->mDebugCount++;
	}
#endif
	if (mNeedsCreateTexture)
	{
		return false;
	}
	if (mIsMissingAsset)
	{
		llassert(!mHasFetcher);
		if (mLastPacketTimer.getElapsedTimeF32() < 600.f)
		{
			return false;
		}
		setIsMissingAsset(FALSE);
	}
	if (!mLoadedCallbackList.empty() && mRawImage.notNull())
	{
		return false;
	}
	S32 current_discard = getCurrentDiscardLevelForFetching();
	S32 desired_discard = getDesiredDiscardLevel();
	F32 decode_priority = getDecodePriority();
	decode_priority = llclamp(decode_priority, 0.0f, maxDecodePriority());
	F32 live_screen_px = 0.f;
	if (mMaxVirtualSize > 1.f)
	{
		live_screen_px = sqrtf(mMaxVirtualSize);
	}
	F32 near_dist = -1.f;
	bool self_wear = false;
	for (U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
	{
		for (U32 i = 0; i < mNumFaces[ch]; ++i)
		{
			LLFace* facep = mFaceList[ch][i];
			if (!facep)
			{
				continue;
			}
			LLViewerObject* obj = facep->getViewerObject();
			if (!obj || obj->isDead() || obj->isBeyondDrawDistance())
			{
				continue;
			}
			LLVector3 pos = obj->getPositionAgent();
			LLVOAvatar* avatar = obj->asAvatar();
			if (!avatar)
			{
				avatar = obj->getAvatar();
			}
			if (!avatar)
			{
				avatar = obj->getAvatarAncestor();
			}
			if (avatar)
			{
				pos = avatar->getPositionAgent();
				if (avatar->isSelf())
				{
					self_wear = true;
				}
			}
			F32 dist = allynFetchPriorityDistance(pos, avatar);
			if (near_dist < 0.f || dist < near_dist)
			{
				near_dist = dist;
			}
		}
	}
	F32 fetch_px = live_screen_px;
	if (near_dist >= 0.f && fetch_px < 8.f)
	{
		fetch_px = 8.f;
	}
	if (mIsFetching)
	{
		S32 fetch_discard = current_discard;
		if (mRawImage.notNull()) sRawCount--;
		if (mAuxRawImage.notNull()) sAuxCount--;
		S32 worker_state = 0;
		bool finished = LLAppViewer::getTextureFetch()->getRequestFinished(getID(), fetch_discard, mRawImage, mAuxRawImage, worker_state);
		if (mRawImage.notNull()) sRawCount++;
		if (mAuxRawImage.notNull())
		{
			mHasAux = TRUE;
			sAuxCount++;
		}
		if (finished)
		{
			mIsFetching = FALSE;
			mLastPacketTimer.reset();
			if (LLAppViewer::getTextureFetch()->getRequestCannotRefine(getID()))
			{
				S32 best = fetch_discard >= 0 ? fetch_discard : current_discard;
				if (best >= 0)
				{
					mMinDiscardLevel = best;
					mNoFinerLevel = true;
				}
			}
		}
		else
		{
			mFetchState = LLAppViewer::getTextureFetch()->getFetchState(mID, mDownloadProgress, mRequestedDownloadPriority,
																		mFetchPriority, mFetchDeltaTime, mRequestDeltaTime, mCanUseHTTP);
		}
		if (mRawImage.notNull())
		{
#if 0
			LLTexturePipelineTester* tester = (LLTexturePipelineTester*)LLMetricPerformanceTesterBasic::getTester(sTesterName);
			if (tester)
			{
				mIsFetched = TRUE;
				tester->updateTextureLoadingStats(this, mRawImage, LLAppViewer::getTextureFetch()->isFromLocalCache(mID));
			}
#endif
			mRawDiscardLevel = fetch_discard;
			if ((mRawImage->getDataSize() > 0 && mRawDiscardLevel >= 0) &&
				(current_discard < 0 || mRawDiscardLevel < current_discard))
			{
				mFullWidth = mRawImage->getWidth() << mRawDiscardLevel;
				mFullHeight = mRawImage->getHeight() << mRawDiscardLevel;
				setTexelsPerImage();
				if(mFullWidth > MAX_IMAGE_SIZE || mFullHeight > MAX_IMAGE_SIZE)
				{
					destroyRawImage();
					LL_WARNS() << "oversize, setting as missing" << LL_ENDL;
					setIsMissingAsset();
					mRawDiscardLevel = INVALID_DISCARD_LEVEL;
					mIsFetching = FALSE;
					mLastPacketTimer.reset();
				}
				else
				{
					mIsRawImageValid = TRUE;
					if (LLAppViewer::getTextureFetch())
					{
						LLAppViewer::getTextureFetch()->noteViewerAccept();
					}
					addToCreateTexture();
				}
				if (mBoostLevel == LLGLTexture::BOOST_ICON)
				{
					S32 expected_width = mKnownDrawWidth > 0 ? mKnownDrawWidth : DEFAULT_ICON_DIMENTIONS;
					S32 expected_height = mKnownDrawHeight > 0 ? mKnownDrawHeight : DEFAULT_ICON_DIMENTIONS;
					if (mRawImage && (mRawImage->getWidth() > expected_width || mRawImage->getHeight() > expected_height))
					{
						mRawImage->scale(expected_width, expected_height);
					}
				}
				return TRUE;
			}
			else
			{
				destroyRawImage();
				return false;
			}
		}
		if (!mIsFetching)
		{
			if ((decode_priority > 0) && (mRawDiscardLevel < 0 || mRawDiscardLevel == INVALID_DISCARD_LEVEL) && worker_state > 1)
			{
				if (getDiscardLevel() < 0)
				{
					if (getFTType() != FTT_MAP_TILE)
					{
						LL_WARNS() << mID
								<< " Fetch failure, setting as missing, decode_priority " << decode_priority
								<< " mRawDiscardLevel " << mRawDiscardLevel
								<< " current_discard " << current_discard
								<< LL_ENDL;
					}
					setIsMissingAsset();
					desired_discard = -1;
				}
				else if (LLAppViewer::getTextureFetch()->getRequestCannotRefine(mID))
				{
					S32 best = current_discard >= 0 ? current_discard : getDiscardLevel();
					if (best >= 0)
					{
						mMinDiscardLevel = best;
					}
				}
				destroyRawImage();
			}
			else if (mRawImage.notNull())
			{
				destroyRawImage();
			}
		}
		else
		{
			static const F32 MAX_HOLD_TIME = 5.0f;
			if(decode_priority > 0.0f || mStopFetchingTimer.getElapsedTimeF32() > MAX_HOLD_TIME)
			{
				mStopFetchingTimer.reset();
				LLAppViewer::getTextureFetch()->updateRequestPriority(mID, decode_priority);
			}
			LLAppViewer::getTextureFetch()->updateRequestScreen(mID, fetch_px, near_dist);
			if (self_wear || mBoostLevel >= LLGLTexture::BOOST_AVATAR_BAKED_SELF)
			{
				LLAppViewer::getTextureFetch()->markRequestUrgent(mID);
			}
		}
	}
	bool make_request = true;
	if (decode_priority <= 0)
	{
		make_request = false;
	}
	else if(mDesiredDiscardLevel > getMaxDiscardLevel())
	{
		make_request = false;
	}
	else if (mNeedsCreateTexture || mIsMissingAsset)
	{
		make_request = false;
	}
	else if (mNoFinerLevel)
	{
		make_request = false;
	}
	else if (current_discard >= 0 && current_discard <= mMinDiscardLevel)
	{
		make_request = false;
	}
	else if(mCachedRawImage.notNull()
			&& mCachedRawImageReady
			&& (current_discard < 0 || current_discard > mCachedRawDiscardLevel))
	{
		make_request = false;
		switchToCachedImage();
	}
	if (make_request)
	{
		if (mIsFetching)
		{
			if (mRequestedDiscardLevel <= desired_discard)
			{
				make_request = false;
			}
		}
		else
		{
			if (current_discard >= 0 && current_discard <= desired_discard)
			{
				make_request = false;
			}
		}
	}
	if (make_request)
	{
		S32 w=0, h=0, c=0;
		if (mFullWidth > 0 && mFullHeight > 0)
		{
			w = mFullWidth;
			h = mFullHeight;
			c = mComponents;
		}
		else if (getDiscardLevel() >= 0)
		{
			w = mGLTexturep->getWidth(0);
			h = mGLTexturep->getHeight(0);
			c = mComponents;
		}
		static LLCachedControl<U32> override_tex_discard_level(gSavedSettings, "TextureDiscardLevel");
		if (override_tex_discard_level != 0)
		{
			desired_discard = override_tex_discard_level;
		}
		bool fetch_request_created = false;
		bool first_show = current_discard < 0;
		bool urgent = self_wear || mBoostLevel >= LLGLTexture::BOOST_AVATAR_BAKED_SELF;
		bool interface_image = mBoostLevel == LLGLTexture::BOOST_UI
			|| mBoostLevel == LLGLTexture::BOOST_ICON
			|| mBoostLevel == LLGLTexture::BOOST_HUD
			|| mBoostLevel == LLGLTexture::BOOST_PREVIEW;
		bool avatar_wear = mBoostLevel == LLGLTexture::BOOST_HIGH
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR_BAKED
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR_SELF
			|| mBoostLevel == LLGLTexture::BOOST_AVATAR_BAKED_SELF;
		bool placed = avatar_wear || near_dist >= 0.f;
		bool defer_refine = !first_show && !urgent && !interface_image && !placed
			&& LLAppViewer::getTextureFetch()->deferFinerFetch();
		bool needs_screen = !urgent && !interface_image && fetch_px < 1.f;
		if (defer_refine || needs_screen)
		{
			make_request = false;
		}
		else fetch_request_created = LLAppViewer::getTextureFetch()->createRequest(mFTType, mUrl, getID(), getTargetHost(), decode_priority,
																			  w, h, c, desired_discard, needsAux(), mCanUseHTTP, fetch_px,
																			  first_show, urgent, interface_image, avatar_wear);
		if (fetch_request_created)
		{
			LLAppViewer::getTextureFetch()->updateRequestScreen(getID(), fetch_px, near_dist);
			mHasFetcher = TRUE;
			mIsFetching = TRUE;
			mRequestedDiscardLevel = desired_discard;
			mFetchState = LLAppViewer::getTextureFetch()->getFetchState(mID, mDownloadProgress, mRequestedDownloadPriority,
													   mFetchPriority, mFetchDeltaTime, mRequestDeltaTime, mCanUseHTTP);
		}
	}
	else if (mHasFetcher && !mIsFetching)
	{
		const F32 FETCH_IDLE_TIME = 5.f;
		if (mLastPacketTimer.getElapsedTimeF32() > FETCH_IDLE_TIME)
		{
 			LL_DEBUGS("Texture") << "exceeded idle time " << FETCH_IDLE_TIME << ", deleting request: " << getID() << LL_ENDL;
			LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
			mHasFetcher = FALSE;
		}
	}
	llassert(mRawImage.notNull() || (!mNeedsCreateTexture && !mIsRawImageValid));
	return mIsFetching ? true : false;
}
void LLViewerFetchedTexture::clearFetchedResults()
{
	if(mNeedsCreateTexture || mIsFetching)
	{
		return;
	}
	cleanup();
	destroyGLTexture();
	if(getDiscardLevel() >= 0)
	{
		mGLTexturep->forceToInvalidateGLTexture();
	}
}
void LLViewerFetchedTexture::forceToDeleteRequest()
{
	if (mHasFetcher)
	{
		mHasFetcher = FALSE;
		mIsFetching = FALSE;
	}
	resetTextureStats();
	mDesiredDiscardLevel = getMaxDiscardLevel() + 1;
}
void LLViewerFetchedTexture::setIsMissingAsset(BOOL is_missing)
{
	if (is_missing == mIsMissingAsset)
	{
		return;
	}
	if (is_missing)
	{
		notifyAboutMissingAsset();
		if (mUrl.empty())
		{
			LL_WARNS() << mID << ": Marking image as missing" << LL_ENDL;
		}
		else
		{
			if (getFTType() != FTT_MAP_TILE)
			{
				LL_WARNS() << mUrl << ": Marking image as missing" << LL_ENDL;
			}
		}
		if (mHasFetcher)
		{
			LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
			mHasFetcher = FALSE;
			mIsFetching = FALSE;
			mFetchState = 0;
			mFetchPriority = 0;
		}
		mLastPacketTimer.reset();
	}
	else
	{
		LL_INFOS() << mID << ": un-flagging missing asset" << LL_ENDL;
	}
	mIsMissingAsset = is_missing;
}
void LLViewerFetchedTexture::setLoadedCallback( loaded_callback_func loaded_callback,
									   S32 discard_level, BOOL keep_imageraw, BOOL needs_aux, void* userdata,
									   LLLoadedCallbackEntry::source_callback_list_t* src_callback_list, BOOL pause)
{
	if (mLoadedCallbackList.empty())
	{
		gTextureList.mCallbackList.insert(this);
		mLoadedCallbackDesiredDiscardLevel = (S8)discard_level;
	}
	else
	{
		mLoadedCallbackDesiredDiscardLevel = llmin(mLoadedCallbackDesiredDiscardLevel, (S8)discard_level);
	}
	if(mPauseLoadedCallBacks)
	{
		if(!pause)
		{
			unpauseLoadedCallbacks(src_callback_list);
		}
	}
	else if(pause)
	{
		pauseLoadedCallbacks(src_callback_list);
	}
	LLLoadedCallbackEntry* entryp = new LLLoadedCallbackEntry(loaded_callback, discard_level, keep_imageraw, userdata, src_callback_list, this, pause);
	mLoadedCallbackList.push_back(entryp);
	mNeedsAux |= needs_aux;
	if(keep_imageraw)
	{
		mSaveRawImage = TRUE;
	}
	if (mNeedsAux && mAuxRawImage.isNull() && getDiscardLevel() >= 0)
	{
		if(mHasAux)
		{
			forceToRefetchTexture();
		}
		else
		{
			LL_WARNS() << "No aux data available for callback for image:" << getID() << LL_ENDL;
		}
	}
	mLastCallBackActiveTime = sCurrentTime ;
        mLastReferencedSavedRawImageTime = sCurrentTime;
}
void LLViewerFetchedTexture::clearCallbackEntryList()
{
	if(mLoadedCallbackList.empty())
	{
		return;
	}
	for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
	{
		LLLoadedCallbackEntry *entryp = *iter;
		entryp->mCallback(FALSE, this, NULL, NULL, 0, TRUE, entryp->mUserData);
		iter = mLoadedCallbackList.erase(iter);
		delete entryp;
	}
	gTextureList.mCallbackList.erase(this);
	mLoadedCallbackDesiredDiscardLevel = S8_MAX;
	if(needsToSaveRawImage())
	{
		destroySavedRawImage();
	}
	return;
}
void LLViewerFetchedTexture::deleteCallbackEntry(const LLLoadedCallbackEntry::source_callback_list_t* callback_list)
{
	if(mLoadedCallbackList.empty() || !callback_list)
	{
		return;
	}
	S32 desired_discard = S8_MAX;
	S32 desired_raw_discard = INVALID_DISCARD_LEVEL;
	for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
	{
		LLLoadedCallbackEntry *entryp = *iter;
		if(entryp->mSourceCallbackList == callback_list)
		{
			entryp->mCallback(FALSE, this, NULL, NULL, 0, TRUE, entryp->mUserData);
			iter = mLoadedCallbackList.erase(iter);
			delete entryp;
		}
		else
		{
			++iter;
			desired_discard = llmin(desired_discard, entryp->mDesiredDiscard);
			if(entryp->mNeedsImageRaw)
			{
				desired_raw_discard = llmin(desired_raw_discard, entryp->mDesiredDiscard);
			}
		}
	}
	mLoadedCallbackDesiredDiscardLevel = desired_discard;
	if (mLoadedCallbackList.empty())
	{
		gTextureList.mCallbackList.erase(this);
		if(needsToSaveRawImage())
		{
			destroySavedRawImage();
		}
	}
	else if(needsToSaveRawImage() && mBoostLevel != LLGLTexture::BOOST_PREVIEW)
	{
		if(desired_raw_discard != INVALID_DISCARD_LEVEL)
		{
			mDesiredSavedRawDiscardLevel = desired_raw_discard;
		}
		else
		{
			destroySavedRawImage();
		}
	}
}
void LLViewerFetchedTexture::unpauseLoadedCallbacks(const LLLoadedCallbackEntry::source_callback_list_t* callback_list)
{
	if(!callback_list)
	{
		mPauseLoadedCallBacks = FALSE;
		return;
	}
	BOOL need_raw = FALSE;
	for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
	{
		LLLoadedCallbackEntry *entryp = *iter++;
		if(entryp->mSourceCallbackList == callback_list)
		{
			entryp->mPaused = FALSE;
			if(entryp->mNeedsImageRaw)
			{
				need_raw = TRUE;
			}
		}
	}
	mPauseLoadedCallBacks = FALSE ;
	mLastCallBackActiveTime = sCurrentTime ;
	mForceCallbackFetch = TRUE;
	if(need_raw)
	{
		mSaveRawImage = TRUE;
	}
}
void LLViewerFetchedTexture::pauseLoadedCallbacks(const LLLoadedCallbackEntry::source_callback_list_t* callback_list)
{
	if(!callback_list)
	{
		return;
	}
	bool paused = true;
	for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
	{
		LLLoadedCallbackEntry *entryp = *iter++;
		if(entryp->mSourceCallbackList == callback_list)
		{
			entryp->mPaused = TRUE;
		}
		else if(!entryp->mPaused)
		{
			paused = false;
		}
	}
	if(paused)
	{
		mPauseLoadedCallBacks = TRUE;
		resetTextureStats();
		mSaveRawImage = FALSE;
	}
}
bool LLViewerFetchedTexture::doLoadedCallbacks()
{
	static const F32 MAX_INACTIVE_TIME = 900.f ;
	static const F32 MAX_IDLE_WAIT_TIME = 5.f ;
	if (mNeedsCreateTexture)
	{
		return false;
	}
	if(mPauseLoadedCallBacks)
	{
		destroyRawImage();
		return false;
	}
	if(sCurrentTime - mLastCallBackActiveTime > MAX_INACTIVE_TIME && !mIsFetching)
	{
		if (mFTType == FTT_SERVER_BAKE)
		{
			LL_INFOS() << "baked texture: " << mID << "clears all call backs due to inactivity." << LL_ENDL;
			LL_INFOS() << mUrl << LL_ENDL;
			LL_INFOS() << "current discard: " << getDiscardLevel() << " current discard for fetch: " << getCurrentDiscardLevelForFetching() <<
				" Desired discard: " << getDesiredDiscardLevel() << "decode Pri: " << getDecodePriority() << LL_ENDL;
		}
		clearCallbackEntryList() ;
		return false ;
	}
	bool res = false;
	if (isMissingAsset())
	{
		if (mFTType == FTT_SERVER_BAKE)
		{
			LL_INFOS() << "baked texture: " << mID << "is missing." << LL_ENDL;
			LL_INFOS() << mUrl << LL_ENDL;
		}
		for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
		{
			LLLoadedCallbackEntry *entryp = *iter++;
			entryp->mCallback(FALSE, this, NULL, NULL, 0, TRUE, entryp->mUserData);
			delete entryp;
		}
		mLoadedCallbackList.clear();
		gTextureList.mCallbackList.erase(this);
		return false;
	}
	S32 gl_discard = getDiscardLevel();
	if (gl_discard == -1)
	{
		gl_discard = MAX_DISCARD_LEVEL + 1;
	}
	S32 current_raw_discard = MAX_DISCARD_LEVEL + 1;
	S32 best_raw_discard = gl_discard;
	S32 current_aux_discard = MAX_DISCARD_LEVEL + 1;
	S32 best_aux_discard = MAX_DISCARD_LEVEL + 1;
	if (mIsRawImageValid)
	{
		best_raw_discard = llmin(best_raw_discard, mRawDiscardLevel);
		best_aux_discard = llmin(best_aux_discard, mRawDiscardLevel);
		current_aux_discard = llmin(current_aux_discard, best_aux_discard);
	}
	else
	{
		best_aux_discard = 0;
	}
	bool run_gl_callbacks = false;
	bool run_raw_callbacks = false;
	bool need_readback = false;
	for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
		iter != mLoadedCallbackList.end(); )
	{
		LLLoadedCallbackEntry *entryp = *iter++;
		if (entryp->mNeedsImageRaw)
		{
			if (mNeedsAux)
			{
				if (entryp->mLastUsedDiscard > current_aux_discard)
				{
					run_raw_callbacks = true;
				}
			}
			else
			{
				if (entryp->mLastUsedDiscard > current_raw_discard)
				{
					run_raw_callbacks = true;
				}
				else if (entryp->mLastUsedDiscard > best_raw_discard)
				{
					need_readback = true;
					run_raw_callbacks = true;
				}
			}
		}
		else
		{
			if (entryp->mLastUsedDiscard > gl_discard)
			{
				run_gl_callbacks = true;
			}
		}
	}
	if (need_readback && (getMaxDiscardLevel() > gl_discard))
	{
		destroyRawImage();
		reloadRawImage(mLoadedCallbackDesiredDiscardLevel);
		llassert_always(mRawImage.notNull());
		llassert_always(!mNeedsAux || mAuxRawImage.notNull());
	}
	if (run_raw_callbacks && mIsRawImageValid && (mRawDiscardLevel <= getMaxDiscardLevel()))
	{
		for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
		{
			callback_list_t::iterator curiter = iter++;
			LLLoadedCallbackEntry *entryp = *curiter;
			if (entryp->mNeedsImageRaw && (entryp->mLastUsedDiscard > mRawDiscardLevel))
			{
				mLastCallBackActiveTime = sCurrentTime;
				if(mNeedsAux && mAuxRawImage.isNull())
				{
					LL_WARNS() << "Raw Image with no Aux Data for callback" << LL_ENDL;
				}
				BOOL final = mRawDiscardLevel <= entryp->mDesiredDiscard ? TRUE : FALSE;
				entryp->mLastUsedDiscard = mRawDiscardLevel;
				entryp->mCallback(TRUE, this, mRawImage, mAuxRawImage, mRawDiscardLevel, final, entryp->mUserData);
				if (final)
				{
					iter = mLoadedCallbackList.erase(curiter);
					delete entryp;
				}
				res = true;
			}
		}
	}
	if (run_gl_callbacks && (gl_discard <= getMaxDiscardLevel()))
	{
		for(callback_list_t::iterator iter = mLoadedCallbackList.begin();
			iter != mLoadedCallbackList.end(); )
		{
			callback_list_t::iterator curiter = iter++;
			LLLoadedCallbackEntry *entryp = *curiter;
			if (!entryp->mNeedsImageRaw && (entryp->mLastUsedDiscard > gl_discard))
			{
				mLastCallBackActiveTime = sCurrentTime;
				BOOL final = gl_discard <= entryp->mDesiredDiscard ? TRUE : FALSE;
				entryp->mLastUsedDiscard = gl_discard;
				entryp->mCallback(TRUE, this, NULL, NULL, gl_discard, final, entryp->mUserData);
				if (final)
				{
					iter = mLoadedCallbackList.erase(curiter);
					delete entryp;
				}
				res = true;
			}
		}
	}
	destroyRawImage();
	if (mLoadedCallbackList.empty())
	{
		gTextureList.mCallbackList.erase(this);
	}
	else if(!res && mForceCallbackFetch && sCurrentTime - mLastCallBackActiveTime > MAX_IDLE_WAIT_TIME && !mIsFetching)
	{
		forceToRefetchTexture(mLoadedCallbackDesiredDiscardLevel, 5.f);
		mForceCallbackFetch = FALSE;
	}
	return res;
}
void LLViewerFetchedTexture::forceImmediateUpdate()
{
	if(!isDeleted())
	{
		return;
	}
	if(mInImageList && mDecodePriority == LLViewerFetchedTexture::maxDecodePriority())
	{
		return;
	}
	gTextureList.forceImmediateUpdate(this);
	return;
}
LLImageRaw* LLViewerFetchedTexture::reloadRawImage(S8 discard_level)
{
	llassert_always(mGLTexturep.notNull());
	llassert_always(discard_level >= 0);
	llassert_always(mComponents > 0);
	if (mRawImage.notNull())
	{
		return NULL;
	}
	if(mSavedRawDiscardLevel >= 0 && mSavedRawDiscardLevel <= discard_level)
	{
		if (mSavedRawDiscardLevel != discard_level && mBoostLevel != BOOST_ICON)
		{
			mRawImage = new LLImageRaw(getWidth(discard_level), getHeight(discard_level), getComponents());
			mRawImage->copy(getSavedRawImage());
		}
		else
		{
			mRawImage = getSavedRawImage();
		}
		mRawDiscardLevel = discard_level;
	}
	else
	{
		if(mCachedRawDiscardLevel > discard_level)
		{
			mRawImage = mCachedRawImage;
			mRawDiscardLevel = mCachedRawDiscardLevel;
		}
		else
		{
			if(mCachedRawDiscardLevel != discard_level)
			{
				mRawImage = new LLImageRaw(getWidth(discard_level), getHeight(discard_level), getComponents());
				mRawImage->copy(mCachedRawImage);
			}
			else
			{
				mRawImage = mCachedRawImage;
			}
			mRawDiscardLevel = discard_level;
		}
	}
	mIsRawImageValid = TRUE;
	sRawCount++;
	return mRawImage;
}
bool LLViewerFetchedTexture::needsToSaveRawImage()
{
	return mForceToSaveRawImage || mSaveRawImage;
}
void LLViewerFetchedTexture::destroyRawImage()
{
	if (mAuxRawImage.notNull() && !needsToSaveRawImage())
	{
		sAuxCount--;
		mAuxRawImage = NULL;
	}
	if (mRawImage.notNull())
	{
		sRawCount--;
		if(mIsRawImageValid)
		{
			if(needsToSaveRawImage())
			{
				saveRawImage();
			}
			setCachedRawImage();
		}
		mRawImage = NULL;
		mIsRawImageValid = FALSE;
		mRawDiscardLevel = INVALID_DISCARD_LEVEL;
	}
}
void LLViewerFetchedTexture::allynReleaseRawMemory(bool drop_cached)
{
	if (!needsToSaveRawImage())
	{
		mSavedRawImage = NULL;
		mSavedRawDiscardLevel = -1;
	}
	if (drop_cached)
	{
		mIsRawImageValid = FALSE;
	}
	destroyRawImage();
	if (drop_cached)
	{
		if (mCachedRawImage.notNull())
		{
			mCachedRawImage->setInCache(false);
		}
		mCachedRawImage = NULL;
		mCachedRawDiscardLevel = -1;
		mCachedRawImageReady = FALSE;
	}
	mNeedsCreateTexture = FALSE;
	mAllynScaleDown = false;
}
void LLViewerFetchedTexture::switchToCachedImage()
{
	if(mCachedRawImage.notNull())
	{
		mRawImage = mCachedRawImage;
		if (getComponents() != mRawImage->getComponents())
		{
			mComponents = mRawImage->getComponents();
			mGLTexturep->setComponents(mComponents);
			gTextureList.dirtyImage(this);
		}
		mIsRawImageValid = TRUE;
		mRawDiscardLevel = mCachedRawDiscardLevel;
		gTextureList.mCreateTextureList.insert(this);
		mNeedsCreateTexture = TRUE;
	}
}
void LLViewerFetchedTexture::setCachedRawImage(S32 discard_level, LLImageRaw* imageraw)
{
	if(imageraw != mRawImage.get())
	{
		if(mCachedRawImage.notNull())
			mCachedRawImage->setInCache(false);
		if (mBoostLevel == LLGLTexture::BOOST_ICON)
		{
			S32 expected_width = mKnownDrawWidth > 0 ? mKnownDrawWidth : DEFAULT_ICON_DIMENTIONS;
			S32 expected_height = mKnownDrawHeight > 0 ? mKnownDrawHeight : DEFAULT_ICON_DIMENTIONS;
			if (imageraw && (imageraw->getWidth() > expected_width || imageraw->getHeight() > expected_height))
			{
				mCachedRawImage = new LLImageRaw(expected_width, expected_height, imageraw->getComponents());
				mCachedRawImage->copyScaled(imageraw);
			}
			else
			{
				mCachedRawImage = imageraw;
			}
		}
		else
		{
			mCachedRawImage = imageraw;
		}
		if(mCachedRawImage.notNull())
			mCachedRawImage->setInCache(true);
		mCachedRawDiscardLevel = discard_level;
		mCachedRawImageReady = TRUE;
	}
}
void LLViewerFetchedTexture::setCachedRawImage()
{
	if(mRawImage == mCachedRawImage)
	{
		return;
	}
	if(!mIsRawImageValid)
	{
		return;
	}
	if(mCachedRawImageReady)
	{
		return;
	}
	if(mCachedRawDiscardLevel < 0 || mCachedRawDiscardLevel > mRawDiscardLevel)
	{
		S32 i = 0;
		S32 w = mRawImage->getWidth();
		S32 h = mRawImage->getHeight();
		S32 max_size = MAX_CACHED_RAW_IMAGE_AREA;
		if(LLGLTexture::BOOST_TERRAIN == mBoostLevel)
		{
			max_size = MAX_CACHED_RAW_TERRAIN_IMAGE_AREA;
		}
		if(mForSculpt)
		{
			max_size = MAX_CACHED_RAW_SCULPT_IMAGE_AREA;
			mCachedRawImageReady = !mRawDiscardLevel;
		}
		else
		{
			mCachedRawImageReady = (!mRawDiscardLevel || ((w * h) >= max_size));
		}
		while(((w >> i) * (h >> i)) > max_size)
		{
			++i;
		}
		if(i)
		{
			if(!(w >> i) || !(h >> i))
			{
				--i;
			}
			if (mRawImage->getComponents() == 5)
			{
				LL_WARNS() << "IMP-582: Trying to scale an image (" << mID << ") with 5 components!" << LL_ENDL;
				mIsRawImageValid = 0;
				return;
			}
			{
				mRawImage = mRawImage->duplicate();
				mRawImage->scale(w >> i, h >> i);
			}
		}
		if(mCachedRawImage.notNull())
			mCachedRawImage->setInCache(false);
		mCachedRawImage = mRawImage;
		if(mCachedRawImage.notNull())
			mCachedRawImage->setInCache(true);
		mRawDiscardLevel += i;
		mCachedRawDiscardLevel = mRawDiscardLevel;
	}
}
void LLViewerFetchedTexture::checkCachedRawSculptImage()
{
	if(mCachedRawImageReady && mCachedRawDiscardLevel > 0)
	{
		if(getDiscardLevel() != 0)
		{
			mCachedRawImageReady = FALSE;
		}
		else if(isForSculptOnly())
		{
			resetTextureStats();
		}
	}
}
void LLViewerFetchedTexture::saveRawImage()
{
	if(mRawImage.isNull() || mRawImage == mSavedRawImage || (mSavedRawDiscardLevel >= 0 && mSavedRawDiscardLevel <= mRawDiscardLevel))
	{
		return;
	}
	if (!mRawImage->getData())
	{
		LL_WARNS() << "mRawImage->getData() returns NULL" << LL_ENDL;
		return;
	}
	mSavedRawDiscardLevel = mRawDiscardLevel;
	if (mBoostLevel == LLGLTexture::BOOST_ICON)
	{
		S32 expected_width = mKnownDrawWidth > 0 ? mKnownDrawWidth : DEFAULT_ICON_DIMENTIONS;
		S32 expected_height = mKnownDrawHeight > 0 ? mKnownDrawHeight : DEFAULT_ICON_DIMENTIONS;
		if (mRawImage->getWidth() > expected_width || mRawImage->getHeight() > expected_height)
		{
			mSavedRawImage = new LLImageRaw(expected_width, expected_height, mRawImage->getComponents());
			mSavedRawImage->copyScaled(mRawImage);
		}
		else
		{
			mSavedRawImage = new LLImageRaw(mRawImage->getData(), mRawImage->getWidth(), mRawImage->getHeight(), mRawImage->getComponents());
		}
	}
	else
	{
		mSavedRawImage = new LLImageRaw(mRawImage->getData(), mRawImage->getWidth(), mRawImage->getHeight(), mRawImage->getComponents());
	}
	if(mForceToSaveRawImage && mSavedRawDiscardLevel <= mDesiredSavedRawDiscardLevel)
	{
		mForceToSaveRawImage = FALSE;
	}
	mLastReferencedSavedRawImageTime = sCurrentTime;
}
void LLViewerFetchedTexture::forceToRefetchTexture(S32 desired_discard, F32 kept_time)
{
	if(mForceToSaveRawImage)
	{
		desired_discard = llmin(desired_discard, mDesiredSavedRawDiscardLevel);
		kept_time = llmax(kept_time, mKeptSavedRawImageTime);
	}
	mForceToSaveRawImage = TRUE ;
	mDesiredSavedRawDiscardLevel = desired_discard ;
	mKeptSavedRawImageTime = kept_time ;
	mLastReferencedSavedRawImageTime = sCurrentTime ;
	mSavedRawImage = NULL ;
	mSavedRawDiscardLevel = -1 ;
}
void LLViewerFetchedTexture::forceToSaveRawImage(S32 desired_discard, F32 kept_time)
{
	mKeptSavedRawImageTime = kept_time;
	mLastReferencedSavedRawImageTime = sCurrentTime;
	if(mSavedRawDiscardLevel > -1 && mSavedRawDiscardLevel <= desired_discard)
	{
		return;
	}
	if(!mForceToSaveRawImage || mDesiredSavedRawDiscardLevel < 0 || mDesiredSavedRawDiscardLevel > desired_discard)
	{
		mForceToSaveRawImage = TRUE;
		mDesiredSavedRawDiscardLevel = desired_discard;
		if(mCachedRawImage.notNull() && mRawImage.isNull() )
		{
			mRawImage = mCachedRawImage;
			mRawDiscardLevel = mCachedRawDiscardLevel;
			saveRawImage();
			mRawImage = NULL;
			mRawDiscardLevel = INVALID_DISCARD_LEVEL;
		}
	}
}
void LLViewerFetchedTexture::destroySavedRawImage()
{
	if(mLastReferencedSavedRawImageTime < mKeptSavedRawImageTime)
	{
		return;
	}
	mForceToSaveRawImage  = FALSE;
	mSaveRawImage = FALSE;
	clearCallbackEntryList();
	mSavedRawImage = NULL ;
	mForceToSaveRawImage  = FALSE ;
	mSaveRawImage = FALSE ;
	mSavedRawDiscardLevel = -1 ;
	mDesiredSavedRawDiscardLevel = -1 ;
	mLastReferencedSavedRawImageTime = 0.0f ;
	mKeptSavedRawImageTime = 0.f ;
	if(mAuxRawImage.notNull())
	{
		sAuxCount--;
		mAuxRawImage = NULL;
	}
}
LLImageRaw* LLViewerFetchedTexture::getSavedRawImage()
{
	mLastReferencedSavedRawImageTime = sCurrentTime;
	return mSavedRawImage;
}
BOOL LLViewerFetchedTexture::hasSavedRawImage() const
{
	return mSavedRawImage.notNull();
}
F32 LLViewerFetchedTexture::getElapsedLastReferencedSavedRawImageTime() const
{
	return sCurrentTime - mLastReferencedSavedRawImageTime;
}
LLUUID LLViewerFetchedTexture::getUploader()
{
	return (mComment.find('a') != mComment.end()) ? LLUUID(mComment['a']) : LLUUID::null;
}
LLDate LLViewerFetchedTexture::getUploadTime()
{
	if (mComment.find('z') != mComment.end())
	{
		struct tm t = {};
		sscanf(mComment['z'].c_str(), "%4d%2d%2d%2d%2d%2d",
			   &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec);
		std::string iso_date = llformat("%d-%d-%dT%d:%d:%dZ", t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
		return LLDate(iso_date);
	}
	return LLDate();
}
std::string LLViewerFetchedTexture::getComment()
{
	return (mComment.find('K') != mComment.end()) ? mComment['K'] : LLStringUtil::null;
}
LLViewerLODTexture::LLViewerLODTexture(const LLUUID& id, FTType f_type, const LLHost& host, BOOL usemipmaps)
	: LLViewerFetchedTexture(id, f_type, host, usemipmaps)
{
	init(TRUE);
}
LLViewerLODTexture::LLViewerLODTexture(const std::string& url, FTType f_type, const LLUUID& id, BOOL usemipmaps)
	: LLViewerFetchedTexture(url, f_type, id, usemipmaps)
{
	init(TRUE);
}
void LLViewerLODTexture::init(bool firstinit)
{
	mTexelsPerImage = 64.f*64.f;
	mDiscardVirtualSize = 0.f;
	mCalculatedDiscardLevel = -1.f;
}
S8 LLViewerLODTexture::getType() const
{
	return LLViewerTexture::LOD_TEXTURE;
}
BOOL LLViewerLODTexture::isUpdateFrozen()
{
	return LLViewerTexture::sFreezeImageScalingDown && !getDiscardLevel();
}
void LLViewerLODTexture::processTextureStats()
{
	updateVirtualSize();
	static LLCachedControl<bool> textures_fullres(gSavedSettings,"TextureLoadFullRes", false);
	if (textures_fullres)
	{
		mDesiredDiscardLevel = 0;
	}
	else if (mDontDiscard || !mUseMipMaps)
	{
		mDesiredDiscardLevel = 0;
		S32 size_cap = (mBoostLevel >= LLGLTexture::BOOST_HIGH) ? MAX_IMAGE_SIZE : (S32)MAX_IMAGE_SIZE_DEFAULT;
		if (mFullWidth > size_cap || mFullHeight > size_cap)
			mDesiredDiscardLevel = 1;
	}
	else if (!LLPipeline::sRenderDeferred && mBoostLevel == LLGLTexture::BOOST_ALM)
	{
		mDesiredDiscardLevel = MAX_DISCARD_LEVEL + 1;
	}
	else if (mBoostLevel < LLGLTexture::BOOST_HIGH && mMaxVirtualSize <= 10.f)
	{
		mDesiredDiscardLevel = llmin(mMinDesiredDiscardLevel, (S8)(MAX_DISCARD_LEVEL + 1));
	}
	else if (!mFullWidth  || !mFullHeight)
	{
		mDesiredDiscardLevel = 	getMaxDiscardLevel();
	}
	else
	{
		F32 screen_px = 0.f;
		if (mKnownDrawWidth && mKnownDrawHeight)
		{
			screen_px = (F32)llmax(mKnownDrawWidth, mKnownDrawHeight);
		}
		if (mMaxVirtualSize > 1.f)
		{
			F32 from_area = sqrtf(mMaxVirtualSize);
			if (from_area > screen_px)
			{
				screen_px = from_area;
			}
		}
		F32 discard_level = (F32)LLImageJ2C::discardLevelForExtent(llmax(mFullWidth, mFullHeight), screen_px);
		if (mBoostLevel < LLGLTexture::BOOST_SCULPTED)
		{
			F32 bias = sDesiredDiscardBias;
			const bool mem_tight = isMemoryForTextureLow() || LLMemory::getMemoryPressureScale() <= 0.35f;
			if (screen_px >= 160.f)
			{
				bias = llmin(bias, 0.f);
			}
			else if (screen_px >= 96.f || getBoundRecently())
			{
				bias = llmin(bias, mem_tight ? 1.5f : 0.75f);
			}
			else if (screen_px >= 64.f)
			{
				bias = llmin(bias, mem_tight ? 2.f : 1.5f);
			}
			discard_level += bias;
			if (screen_px < 96.f)
			{
				discard_level *= sDesiredDiscardScale;
			}
			discard_level += sCameraMovingDiscardBias;
		}
		discard_level = floorf(discard_level);
		F32 min_discard = 0.f;
		U32 desired_size = MAX_IMAGE_SIZE_DEFAULT;
		if (mBoostLevel >= LLGLTexture::BOOST_HIGH)
		{
			desired_size = (U32)MAX_IMAGE_SIZE;
			S32 fullwidth = llmin(mFullWidth, MAX_IMAGE_SIZE);
			S32 fullheight = llmin(mFullHeight, MAX_IMAGE_SIZE);
			mTexelsPerImage = (F32)fullwidth * (F32)fullheight;
		}
		else if (mBoostLevel <= LLGLTexture::BOOST_SCULPTED)
		{
			desired_size = DESIRED_NORMAL_TEXTURE_SIZE;
		}
		if ((U32)mFullWidth > desired_size || (U32)mFullHeight > desired_size)
			min_discard = 1.f;
		discard_level = llclamp(discard_level, min_discard, (F32)MAX_DISCARD_LEVEL);
		mDesiredDiscardLevel = llmin(getMaxDiscardLevel() + 1, (S32)discard_level);
		mDesiredDiscardLevel = llmin(mMinDesiredDiscardLevel, mDesiredDiscardLevel);
		S32 current_discard = getDiscardLevel();
		if (sDesiredDiscardBias > 0.0f && mBoostLevel < LLGLTexture::BOOST_SCULPTED && current_discard >= 0)
		{
			const bool force_down = desired_discard_bias_max <= sDesiredDiscardBias && !mForceToSaveRawImage;
			const bool over_total = sTotalTextureMemory > sMaxTotalTextureMem * texmem_middle_bound_scale;
			const bool over_bound = over_total
				|| sBoundTextureMemory > sMaxBoundTextureMemory * texmem_middle_bound_scale;
			const bool can_down_visible = force_down
				|| (!getBoundRecently() && over_total)
				|| (over_bound && mDesiredDiscardLevel >= mCachedRawDiscardLevel && screen_px < 96.f);
			if (can_down_visible)
			{
				scaleDown();
			}
		}
	}
	if(mForceToSaveRawImage && mDesiredSavedRawDiscardLevel >= 0)
	{
		mDesiredDiscardLevel = llmin(mDesiredDiscardLevel, (S8)mDesiredSavedRawDiscardLevel);
	}
	else if (LLPipeline::sMemAllocationThrottled && !getBoundRecently())
	{
		if (scaleDown())
		{
			mDesiredDiscardLevel = mCachedRawDiscardLevel;
		}
	}
	S32 shown = getDiscardLevel();
	if (mAllynHeldDown)
	{
		const F32 held = sCurrentTime - mAllynHeldDownTime;
		if (shown < 0
			|| needsToSaveRawImage()
			|| !mLoadedCallbackList.empty()
			|| (held > 1.f && getTimePassedSinceLastBound() < held - 1.f))
		{
			mAllynHeldDown = false;
		}
		else if (mDesiredDiscardLevel < shown)
		{
			mDesiredDiscardLevel = (S8)shown;
		}
	}
	if (shown >= 0 && mDesiredDiscardLevel > shown && mBoostLevel < LLGLTexture::BOOST_SCULPTED && mDesiredDiscardLevel < shown + 2)
	{
		mDesiredDiscardLevel = (S8)shown;
	}
}
bool LLViewerLODTexture::scaleDown()
{
	if (!hasGLTexture() || mCachedRawImage.isNull() || mCachedRawDiscardLevel <= getDiscardLevel())
	{
		return false;
	}
	if (mBoostLevel > LLGLTexture::BOOST_ALM || mNeedsCreateTexture || mIsFetching)
	{
		return false;
	}
	if (needsToSaveRawImage() || !mLoadedCallbackList.empty())
	{
		return false;
	}
	if (mHasFetcher)
	{
		if (LLAppViewer::getTextureFetch())
		{
			LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
		}
		mHasFetcher = FALSE;
	}
	switchToCachedImage();
	mAllynScaleDown = true;
	mNoFinerLevel = false;
	return true;
}
void LLViewerMediaTexture::updateClass()
{
	static const F32 MAX_INACTIVE_TIME = 30.f;
#if 0
	gSavedSettings.setBOOL("AudioStreamingMedia", true);
#endif
	for(media_map_t::iterator iter = sMediaMap.begin(); iter != sMediaMap.end(); )
	{
		LLViewerMediaTexture* mediap = iter->second;
		if(mediap->getNumRefs() == 1)
		{
			if(mediap->getLastReferencedTimer()->getElapsedTimeF32() > MAX_INACTIVE_TIME)
			{
				media_map_t::iterator cur = iter++;
				sMediaMap.erase(cur);
				continue;
			}
		}
		++iter;
	}
}
void LLViewerMediaTexture::removeMediaImplFromTexture(const LLUUID& media_id)
{
	LLViewerMediaTexture* media_tex = findMediaTexture(media_id);
	if(media_tex)
	{
		media_tex->invalidateMediaImpl();
	}
}
void LLViewerMediaTexture::cleanUpClass()
{
	sMediaMap.clear();
}
LLViewerMediaTexture* LLViewerMediaTexture::findMediaTexture(const LLUUID& media_id)
{
	media_map_t::iterator iter = sMediaMap.find(media_id);
	if(iter == sMediaMap.end())
	{
		return NULL;
	}
	LLViewerMediaTexture* media_tex = iter->second;
	media_tex->setMediaImpl();
	media_tex->getLastReferencedTimer()->reset();
	return media_tex;
}
LLViewerMediaTexture::LLViewerMediaTexture(const LLUUID& id, BOOL usemipmaps, LLImageGL* gl_image)
	: LLViewerTexture(id, usemipmaps),
	mMediaImplp(NULL),
	mUpdateVirtualSizeTime(0)
{
	sMediaMap.insert(std::make_pair(id, this));
	mGLTexturep = gl_image;
	if(mGLTexturep.isNull())
	{
		generateGLTexture();
	}
	mGLTexturep->setAllowCompression(false);
	mGLTexturep->setNeedsAlphaAndPickMask(FALSE);
	mIsPlaying = FALSE;
	setMediaImpl();
	setCategory(LLGLTexture::MEDIA);
	LLViewerTexture* tex = gTextureList.findImage(mID, TEX_LIST_STANDARD);
	if(tex)
	{
		tex->setParcelMedia(this);
	}
}
LLViewerMediaTexture::~LLViewerMediaTexture()
{
	LLViewerTexture* tex = gTextureList.findImage(mID, TEX_LIST_STANDARD);
	if(tex)
	{
		tex->setParcelMedia(NULL);
	}
}
void LLViewerMediaTexture::reinit(BOOL usemipmaps )
{
	llassert(mGLTexturep.notNull());
	mUseMipMaps = usemipmaps;
	getLastReferencedTimer()->reset();
	mGLTexturep->setUseMipMaps(mUseMipMaps);
	mGLTexturep->setNeedsAlphaAndPickMask(FALSE);
}
void LLViewerMediaTexture::setUseMipMaps(BOOL mipmap)
{
	mUseMipMaps = mipmap;
	if(mGLTexturep.notNull())
	{
		mGLTexturep->setUseMipMaps(mipmap);
	}
}
S8 LLViewerMediaTexture::getType() const
{
	return LLViewerTexture::MEDIA_TEXTURE;
}
void LLViewerMediaTexture::invalidateMediaImpl()
{
	mMediaImplp = NULL;
}
void LLViewerMediaTexture::setMediaImpl()
{
	if(!mMediaImplp)
	{
		mMediaImplp = LLViewerMedia::getMediaImplFromTextureID(mID);
	}
}
BOOL LLViewerMediaTexture::findFaces()
{
	mMediaFaceList.clear();
	BOOL ret = TRUE;
	LLViewerTexture* tex = gTextureList.findImage(mID, TEX_LIST_STANDARD);
	if(tex)
	{
		for (U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
		{
			const ll_face_list_t* face_list = tex->getFaceList(ch);
			U32 end = tex->getNumFaces(ch);
			for(U32 i = 0; i < end; i++)
			{
				mMediaFaceList.push_back((*face_list)[i]);
			}
		}
	}
	if(!mMediaImplp)
	{
		return TRUE;
	}
	const std::list< LLVOVolume* >* obj_list = mMediaImplp->getObjectList();
	std::list< LLVOVolume* >::const_iterator iter = obj_list->begin();
	for(; iter != obj_list->end(); ++iter)
	{
		LLVOVolume* obj = *iter;
		if(obj->mDrawable.isNull())
		{
			ret = FALSE;
			continue;
		}
		S32 face_id = -1;
		S32 num_faces = obj->mDrawable->getNumFaces();
		while((face_id = obj->getFaceIndexWithMediaImpl(mMediaImplp, face_id)) > -1 && face_id < num_faces)
		{
			LLFace* facep = obj->mDrawable->getFace(face_id);
			if(facep)
			{
				mMediaFaceList.push_back(facep);
			}
			else
			{
				ret = FALSE;
			}
		}
	}
	return ret;
}
void LLViewerMediaTexture::initVirtualSize()
{
	if(mIsPlaying)
	{
		return;
	}
	findFaces();
	for(std::list< LLFace* >::iterator iter = mMediaFaceList.begin(); iter!= mMediaFaceList.end(); ++iter)
	{
		addTextureStats((*iter)->getVirtualSize());
	}
}
void LLViewerMediaTexture::addMediaToFace(LLFace* facep)
{
	if(facep)
	{
		facep->setHasMedia(true);
	}
	if(!mIsPlaying)
	{
		return;
	}
	switchTexture(LLRender::DIFFUSE_MAP, facep);
}
void LLViewerMediaTexture::removeMediaFromFace(LLFace* facep)
{
	if(!facep)
	{
		return;
	}
	facep->setHasMedia(false);
	if(!mIsPlaying)
	{
		return;
	}
	mIsPlaying = FALSE;
	switchTexture(LLRender::DIFFUSE_MAP, facep);
	mIsPlaying = TRUE;
	if(getTotalNumFaces() < 1)
	{
		stopPlaying();
	}
}
void LLViewerMediaTexture::addFace(U32 ch, LLFace* facep)
{
	LLViewerTexture::addFace(ch, facep);
	const LLTextureEntry* te = facep->getTextureEntry();
	if(te && te->getID().notNull())
	{
		LLViewerTexture* tex = gTextureList.findImage(te->getID(), TEX_LIST_STANDARD);
		if(tex)
		{
			mTextureList.push_back(tex);
			return;
		}
	}
	if(facep->getTexture() && facep->getTexture() != this && facep->getTexture()->getID() == mID)
	{
		mTextureList.push_back(facep->getTexture());
		return;
	}
	if(te && te->getID().notNull())
	{
		LL_ERRS() << "The face does not have a valid texture before media texture." << LL_ENDL;
	}
}
void LLViewerMediaTexture::removeFace(U32 ch, LLFace* facep)
{
	LLViewerTexture::removeFace(ch, facep);
	const LLTextureEntry* te = facep->getTextureEntry();
	if(te && te->getID().notNull())
	{
		LLViewerTexture* tex = gTextureList.findImage(te->getID(), TEX_LIST_STANDARD);
		if(tex)
		{
			for(std::list< LLPointer<LLViewerTexture> >::iterator iter = mTextureList.begin();
				iter != mTextureList.end(); ++iter)
			{
				if(*iter == tex)
				{
					mTextureList.erase(iter);
					return;
				}
			}
			std::vector<const LLTextureEntry*> te_list;
			for (U32 ch = 0; ch < 3; ++ch)
			{
				llassert(mNumFaces[ch] <= mFaceList[ch].size());
				for(U32 j = 0; j < mNumFaces[ch]; j++)
				{
					te_list.push_back(mFaceList[ch][j]->getTextureEntry());
				}
			}
			if (te_list.empty())
			{
				mTextureList.clear();
				return;
			}
			S32 end = te_list.size();
			for(std::list< LLPointer<LLViewerTexture> >::iterator iter = mTextureList.begin();
				iter != mTextureList.end(); ++iter)
			{
				S32 i = 0;
				for(i = 0; i < end; i++)
				{
					if(te_list[i] && te_list[i]->getID() == (*iter)->getID())
					{
						te_list[i] = NULL;
						break;
					}
				}
				if(i == end)
				{
					mTextureList.erase(iter);
					return;
				}
			}
		}
	}
	for(std::list< LLPointer<LLViewerTexture> >::iterator iter = mTextureList.begin();
				iter != mTextureList.end(); ++iter)
	{
		if((*iter)->getID() == mID)
		{
			mTextureList.erase(iter);
			return;
		}
	}
	if(te && te->getID().notNull())
	{
		LL_ERRS() << "mTextureList texture reference number is corrupted. Texture id: " << te->getID() << " List size: " << (U32)mTextureList.size() << LL_ENDL;
	}
}
void LLViewerMediaTexture::stopPlaying()
{
	mIsPlaying = FALSE;
}
void LLViewerMediaTexture::switchTexture(U32 ch, LLFace* facep)
{
	if(facep)
	{
		if(facep->getTexture() && facep->getTexture() != this
			&& facep->getTexture()->getType() == LLViewerTexture::MEDIA_TEXTURE)
		{
			if(mID == facep->getTexture()->getID())
			{
				return;
			}
		}
		if(mIsPlaying)
		{
			facep->switchTexture(ch, this);
		}
		else
		{
			const LLTextureEntry* te = facep->getTextureEntry();
			if(te)
			{
				LLViewerTexture* tex = te->getID().notNull() ? gTextureList.findImage(te->getID(), TEX_LIST_STANDARD) : NULL;
				if(!tex && te->getID() != mID)
				{
					tex = gTextureList.findImage(mID, TEX_LIST_STANDARD);
				}
				if(!tex)
				{
					tex = LLViewerFetchedTexture::sDefaultImagep;
				}
				facep->switchTexture(ch, tex);
			}
		}
	}
}
void LLViewerMediaTexture::setPlaying(BOOL playing)
{
	if(!mMediaImplp)
	{
		return;
	}
	if(!playing && !mIsPlaying)
	{
		return;
	}
	if(playing == mIsPlaying && !mMediaImplp->isUpdated())
	{
		return;
	}
	mIsPlaying = playing;
	if(mIsPlaying)
	{
		if(findFaces())
		{
			mMediaImplp->setUpdated(FALSE);
		}
		if(mMediaFaceList.empty())
		{
			stopPlaying();
			return;
		}
		for(std::list< LLFace* >::iterator iter = mMediaFaceList.begin(); iter!= mMediaFaceList.end(); ++iter)
		{
			switchTexture(LLRender::DIFFUSE_MAP, *iter);
		}
	}
	else
	{
		U32 ch = LLRender::DIFFUSE_MAP;
		llassert(mNumFaces[ch] <= mFaceList[ch].size());
		for(U32 i = mNumFaces[ch]; i; i--)
		{
			switchTexture(ch, mFaceList[ch][i - 1]);
		}
	}
	return;
}
F32 LLViewerMediaTexture::getMaxVirtualSize()
{
	if(LLFrameTimer::getFrameCount() == mUpdateVirtualSizeTime)
	{
		return mMaxVirtualSize;
	}
	mUpdateVirtualSizeTime = LLFrameTimer::getFrameCount();
	if(!mMaxVirtualSizeResetCounter)
	{
		addTextureStats(0.f, FALSE);
	}
	if(mIsPlaying)
	{
		for (U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
		{
			llassert(mNumFaces[ch] <= mFaceList[ch].size());
			for(U32 i = 0; i < mNumFaces[ch]; i++)
			{
				LLFace* facep = mFaceList[ch][i];
				if (facep && facep->getDrawable() && facep->getDrawable()->isRecentlyVisible())
				{
					addTextureStats(facep->getVirtualSize());
				}
			}
		}
	}
	else
	{
		findFaces();
		if(!mMediaFaceList.empty())
		{
			for(std::list< LLFace* >::iterator iter = mMediaFaceList.begin(); iter!= mMediaFaceList.end(); ++iter)
			{
				LLFace* facep = *iter;
				if (facep && facep->getDrawable() && facep->getDrawable()->isRecentlyVisible())
				{
					addTextureStats(facep->getVirtualSize());
				}
			}
		}
	}
	if(mMaxVirtualSizeResetCounter > 0)
	{
		mMaxVirtualSizeResetCounter--;
	}
	reorganizeFaceList();
	reorganizeVolumeList();
	return mMaxVirtualSize;
}
#if 0
LLTexturePipelineTester::LLTexturePipelineTester() : LLMetricPerformanceTesterWithSession(sTesterName)
{
	addMetric("TotalBytesLoaded");
	addMetric("TotalBytesLoadedFromCache");
	addMetric("TotalBytesLoadedForLargeImage");
	addMetric("TotalBytesLoadedForSculpties");
	addMetric("StartFetchingTime");
	addMetric("TotalGrayTime");
	addMetric("TotalStablizingTime");
	addMetric("StartTimeLoadingSculpties");
	addMetric("EndTimeLoadingSculpties");
	addMetric("Time");
	addMetric("TotalBytesBound");
	addMetric("TotalBytesBoundForLargeImage");
	addMetric("PercentageBytesBound");
	mTotalBytesLoaded = (S32Bytes)0;
	mTotalBytesLoadedFromCache = (S32Bytes)0;
	mTotalBytesLoadedForLargeImage = (S32Bytes)0;
	mTotalBytesLoadedForSculpties = (S32Bytes)0;
	reset();
}
LLTexturePipelineTester::~LLTexturePipelineTester()
{
	LLViewerTextureManager::sTesterp = NULL;
}
void LLTexturePipelineTester::update()
{
	mLastTotalBytesUsed = mTotalBytesUsed;
	mLastTotalBytesUsedForLargeImage = mTotalBytesUsedForLargeImage;
	mTotalBytesUsed = (S32Bytes)0;
	mTotalBytesUsedForLargeImage = (S32Bytes)0;
	if(LLAppViewer::getTextureFetch()->getNumRequests() > 0)
	{
		if(mPause)
		{
			reset();
			mStartFetchingTime = LLImageGL::sLastFrameTime;
			mPause = FALSE;
		}
		if(mUsingDefaultTexture)
		{
			mUsingDefaultTexture = FALSE;
			mTotalGrayTime = LLImageGL::sLastFrameTime - mStartFetchingTime;
		}
		updateStablizingTime();
		outputTestResults();
	}
	else if(!mPause)
	{
		mPause = TRUE;
		outputTestResults();
		reset();
	}
}
void LLTexturePipelineTester::reset()
{
	mPause = TRUE;
	mUsingDefaultTexture = FALSE;
	mStartStablizingTime = 0.0f;
	mEndStablizingTime = 0.0f;
	mTotalBytesUsed = (S32Bytes)0;
	mTotalBytesUsedForLargeImage = (S32Bytes)0;
	mLastTotalBytesUsed = (S32Bytes)0;
	mLastTotalBytesUsedForLargeImage = (S32Bytes)0;
	mStartFetchingTime = 0.0f;
	mTotalGrayTime = 0.0f;
	mTotalStablizingTime = 0.0f;
	mStartTimeLoadingSculpties = 1.0f;
	mEndTimeLoadingSculpties = 0.0f;
}
void LLTexturePipelineTester::outputTestRecord(LLSD *sd)
{
	std::string currentLabel = getCurrentLabelName();
	(*sd)[currentLabel]["TotalBytesLoaded"]              = (LLSD::Integer)mTotalBytesLoaded.value();
	(*sd)[currentLabel]["TotalBytesLoadedFromCache"]     = (LLSD::Integer)mTotalBytesLoadedFromCache.value();
	(*sd)[currentLabel]["TotalBytesLoadedForLargeImage"] = (LLSD::Integer)mTotalBytesLoadedForLargeImage.value();
	(*sd)[currentLabel]["TotalBytesLoadedForSculpties"]  = (LLSD::Integer)mTotalBytesLoadedForSculpties.value();
	(*sd)[currentLabel]["StartFetchingTime"]             = (LLSD::Real)mStartFetchingTime;
	(*sd)[currentLabel]["TotalGrayTime"]                 = (LLSD::Real)mTotalGrayTime;
	(*sd)[currentLabel]["TotalStablizingTime"]           = (LLSD::Real)mTotalStablizingTime;
	(*sd)[currentLabel]["StartTimeLoadingSculpties"]     = (LLSD::Real)mStartTimeLoadingSculpties;
	(*sd)[currentLabel]["EndTimeLoadingSculpties"]       = (LLSD::Real)mEndTimeLoadingSculpties;
	(*sd)[currentLabel]["Time"]                          = LLImageGL::sLastFrameTime;
	(*sd)[currentLabel]["TotalBytesBound"]               = (LLSD::Integer)mLastTotalBytesUsed.value();
	(*sd)[currentLabel]["TotalBytesBoundForLargeImage"]  = (LLSD::Integer)mLastTotalBytesUsedForLargeImage.value();
	(*sd)[currentLabel]["PercentageBytesBound"]          = (LLSD::Real)(100.f * mLastTotalBytesUsed / mTotalBytesLoaded);
}
void LLTexturePipelineTester::updateTextureBindingStats(const LLViewerTexture* imagep)
{
	U32Bytes mem_size = imagep->getTextureMemory();
	mTotalBytesUsed += mem_size;
	if(MIN_LARGE_IMAGE_AREA <= (U32)(mem_size.value() / (U32)imagep->getComponents()))
	{
		mTotalBytesUsedForLargeImage += mem_size;
	}
}
void LLTexturePipelineTester::updateTextureLoadingStats(const LLViewerFetchedTexture* imagep, const LLImageRaw* raw_imagep, BOOL from_cache)
{
	U32Bytes data_size = (U32Bytes)raw_imagep->getDataSize();
	mTotalBytesLoaded += data_size;
	if(from_cache)
	{
		mTotalBytesLoadedFromCache += data_size;
	}
	if(MIN_LARGE_IMAGE_AREA <= (U32)(data_size.value() / (U32)raw_imagep->getComponents()))
	{
		mTotalBytesLoadedForLargeImage += data_size;
	}
	if(imagep->forSculpt())
	{
		mTotalBytesLoadedForSculpties += data_size;
		if(mStartTimeLoadingSculpties > mEndTimeLoadingSculpties)
		{
			mStartTimeLoadingSculpties = LLImageGL::sLastFrameTime;
		}
		mEndTimeLoadingSculpties = LLImageGL::sLastFrameTime;
	}
}
void LLTexturePipelineTester::updateGrayTextureBinding()
{
	mUsingDefaultTexture = TRUE;
}
void LLTexturePipelineTester::setStablizingTime()
{
	if(mStartStablizingTime <= mStartFetchingTime)
	{
		mStartStablizingTime = LLImageGL::sLastFrameTime;
	}
	mEndStablizingTime = LLImageGL::sLastFrameTime;
}
void LLTexturePipelineTester::updateStablizingTime()
{
	if(mStartStablizingTime > mStartFetchingTime)
	{
		F32 t = mEndStablizingTime - mStartStablizingTime;
		if(t > F_ALMOST_ZERO && (t - mTotalStablizingTime) < F_ALMOST_ZERO)
		{
			mTotalStablizingTime = LLImageGL::sLastFrameTime - mStartStablizingTime;
			mStartStablizingTime = 0.f;
			mEndStablizingTime = 0.f;
		}
		else
		{
			mTotalStablizingTime = t;
		}
	}
	mTotalStablizingTime = 0.f;
}
void LLTexturePipelineTester::compareTestSessions(std::ofstream* os)
{
	LLTexturePipelineTester::LLTextureTestSession* base_sessionp = dynamic_cast<LLTexturePipelineTester::LLTextureTestSession*>(mBaseSessionp);
	LLTexturePipelineTester::LLTextureTestSession* current_sessionp = dynamic_cast<LLTexturePipelineTester::LLTextureTestSession*>(mCurrentSessionp);
	if(!base_sessionp || !current_sessionp)
	{
		LL_ERRS() << "type of test session does not match!" << LL_ENDL;
	}
	*os << llformat("%s\n", getTesterName().c_str());
	*os << llformat("AggregateResults\n");
	compareTestResults(os, "TotalFetchingTime", base_sessionp->mTotalFetchingTime, current_sessionp->mTotalFetchingTime);
	compareTestResults(os, "TotalGrayTime", base_sessionp->mTotalGrayTime, current_sessionp->mTotalGrayTime);
	compareTestResults(os, "TotalStablizingTime", base_sessionp->mTotalStablizingTime, current_sessionp->mTotalStablizingTime);
	compareTestResults(os, "StartTimeLoadingSculpties", base_sessionp->mStartTimeLoadingSculpties, current_sessionp->mStartTimeLoadingSculpties);
	compareTestResults(os, "TotalTimeLoadingSculpties", base_sessionp->mTotalTimeLoadingSculpties, current_sessionp->mTotalTimeLoadingSculpties);
	compareTestResults(os, "TotalBytesLoaded", base_sessionp->mTotalBytesLoaded, current_sessionp->mTotalBytesLoaded);
	compareTestResults(os, "TotalBytesLoadedFromCache", base_sessionp->mTotalBytesLoadedFromCache, current_sessionp->mTotalBytesLoadedFromCache);
	compareTestResults(os, "TotalBytesLoadedForLargeImage", base_sessionp->mTotalBytesLoadedForLargeImage, current_sessionp->mTotalBytesLoadedForLargeImage);
	compareTestResults(os, "TotalBytesLoadedForSculpties", base_sessionp->mTotalBytesLoadedForSculpties, current_sessionp->mTotalBytesLoadedForSculpties);
	*os << llformat("InstantResults\n");
	S32 size = llmin(base_sessionp->mInstantPerformanceListCounter, current_sessionp->mInstantPerformanceListCounter);
	for(S32 i = 0; i < size; i++)
	{
		*os << llformat("Time(B-T)-%.4f-%.4f\n", base_sessionp->mInstantPerformanceList[i].mTime, current_sessionp->mInstantPerformanceList[i].mTime);
		compareTestResults(os, "AverageBytesUsedPerSecond", base_sessionp->mInstantPerformanceList[i].mAverageBytesUsedPerSecond,
			current_sessionp->mInstantPerformanceList[i].mAverageBytesUsedPerSecond);
		compareTestResults(os, "AverageBytesUsedForLargeImagePerSecond", base_sessionp->mInstantPerformanceList[i].mAverageBytesUsedForLargeImagePerSecond,
			current_sessionp->mInstantPerformanceList[i].mAverageBytesUsedForLargeImagePerSecond);
		compareTestResults(os, "AveragePercentageBytesUsedPerSecond", base_sessionp->mInstantPerformanceList[i].mAveragePercentageBytesUsedPerSecond,
			current_sessionp->mInstantPerformanceList[i].mAveragePercentageBytesUsedPerSecond);
	}
	if(size < base_sessionp->mInstantPerformanceListCounter)
	{
		for(S32 i = size; i < base_sessionp->mInstantPerformanceListCounter; i++)
		{
			*os << llformat("Time(B-T)-%.4f- \n", base_sessionp->mInstantPerformanceList[i].mTime);
			*os << llformat(", AverageBytesUsedPerSecond, %d, N/A \n", base_sessionp->mInstantPerformanceList[i].mAverageBytesUsedPerSecond);
			*os << llformat(", AverageBytesUsedForLargeImagePerSecond, %d, N/A \n", base_sessionp->mInstantPerformanceList[i].mAverageBytesUsedForLargeImagePerSecond);
			*os << llformat(", AveragePercentageBytesUsedPerSecond, %.4f, N/A \n", base_sessionp->mInstantPerformanceList[i].mAveragePercentageBytesUsedPerSecond);
		}
	}
	else if(size < current_sessionp->mInstantPerformanceListCounter)
	{
		for(S32 i = size; i < current_sessionp->mInstantPerformanceListCounter; i++)
		{
			*os << llformat("Time(B-T)- -%.4f\n", current_sessionp->mInstantPerformanceList[i].mTime);
			*os << llformat(", AverageBytesUsedPerSecond, N/A, %d\n", current_sessionp->mInstantPerformanceList[i].mAverageBytesUsedPerSecond);
			*os << llformat(", AverageBytesUsedForLargeImagePerSecond, N/A, %d\n", current_sessionp->mInstantPerformanceList[i].mAverageBytesUsedForLargeImagePerSecond);
			*os << llformat(", AveragePercentageBytesUsedPerSecond, N/A, %.4f\n", current_sessionp->mInstantPerformanceList[i].mAveragePercentageBytesUsedPerSecond);
		}
	}
}
LLMetricPerformanceTesterWithSession::LLTestSession* LLTexturePipelineTester::loadTestSession(LLSD* log)
{
	LLTexturePipelineTester::LLTextureTestSession* sessionp = new LLTexturePipelineTester::LLTextureTestSession();
	if(!sessionp)
	{
		return NULL;
	}
	F32 total_fetching_time = 0.f;
	F32 total_gray_time = 0.f;
	F32 total_stablizing_time = 0.f;
	F32 total_loading_sculpties_time = 0.f;
	F32 start_fetching_time = -1.f;
	F32 start_fetching_sculpties_time = 0.f;
	F32 last_time = 0.0f;
	S32 frame_count = 0;
	sessionp->mInstantPerformanceListCounter = 0;
	sessionp->mInstantPerformanceList.resize(128);
	sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedPerSecond = 0;
	sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedForLargeImagePerSecond = 0;
	sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAveragePercentageBytesUsedPerSecond = 0.f;
	sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mTime = 0.f;
	std::string currentLabel = getCurrentLabelName();
	BOOL in_log = (*log).has(currentLabel);
	while (in_log)
	{
		LLSD::String label = currentLabel;
		if(sessionp->mInstantPerformanceListCounter >= (S32)sessionp->mInstantPerformanceList.size())
		{
			sessionp->mInstantPerformanceList.resize(sessionp->mInstantPerformanceListCounter + 128);
		}
		F32 start_time = (*log)[label]["StartFetchingTime"].asReal();
		F32 cur_time   = (*log)[label]["Time"].asReal();
		if(start_time - start_fetching_time > F_ALMOST_ZERO)
		{
			sessionp->mTotalFetchingTime += total_fetching_time;
			sessionp->mTotalGrayTime += total_gray_time;
			sessionp->mTotalStablizingTime += total_stablizing_time;
			sessionp->mStartTimeLoadingSculpties = start_fetching_sculpties_time;
			sessionp->mTotalTimeLoadingSculpties += total_loading_sculpties_time;
			start_fetching_time = start_time;
			total_fetching_time = 0.0f;
			total_gray_time = 0.f;
			total_stablizing_time = 0.f;
			total_loading_sculpties_time = 0.f;
		}
		else
		{
			total_fetching_time = cur_time - start_time;
			total_gray_time = (*log)[label]["TotalGrayTime"].asReal();
			total_stablizing_time = (*log)[label]["TotalStablizingTime"].asReal();
			total_loading_sculpties_time = (*log)[label]["EndTimeLoadingSculpties"].asReal() - (*log)[label]["StartTimeLoadingSculpties"].asReal();
			if(start_fetching_sculpties_time < 0.f && total_loading_sculpties_time > 0.f)
			{
				start_fetching_sculpties_time = (*log)[label]["StartTimeLoadingSculpties"].asReal();
			}
		}
		sessionp->mTotalBytesLoaded = (*log)[label]["TotalBytesLoaded"].asInteger();
		sessionp->mTotalBytesLoadedFromCache = (*log)[label]["TotalBytesLoadedFromCache"].asInteger();
		sessionp->mTotalBytesLoadedForLargeImage = (*log)[label]["TotalBytesLoadedForLargeImage"].asInteger();
		sessionp->mTotalBytesLoadedForSculpties = (*log)[label]["TotalBytesLoadedForSculpties"].asInteger();
		sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedPerSecond +=
			(*log)[label]["TotalBytesBound"].asInteger();
		sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedForLargeImagePerSecond +=
			(*log)[label]["TotalBytesBoundForLargeImage"].asInteger();
		sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAveragePercentageBytesUsedPerSecond +=
			(*log)[label]["PercentageBytesBound"].asReal();
		frame_count++;
		if(cur_time - last_time >= 1.0f)
		{
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedPerSecond /= frame_count;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedForLargeImagePerSecond /= frame_count;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAveragePercentageBytesUsedPerSecond /= frame_count;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mTime = last_time;
			frame_count = 0;
			last_time = cur_time;
			sessionp->mInstantPerformanceListCounter++;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedPerSecond = 0;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAverageBytesUsedForLargeImagePerSecond = 0;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mAveragePercentageBytesUsedPerSecond = 0.f;
			sessionp->mInstantPerformanceList[sessionp->mInstantPerformanceListCounter].mTime = 0.f;
		}
		incrementCurrentCount();
		currentLabel = getCurrentLabelName();
		in_log = (*log).has(currentLabel);
	}
	sessionp->mTotalFetchingTime += total_fetching_time;
	sessionp->mTotalGrayTime += total_gray_time;
	sessionp->mTotalStablizingTime += total_stablizing_time;
	if(sessionp->mStartTimeLoadingSculpties < 0.f)
	{
		sessionp->mStartTimeLoadingSculpties = start_fetching_sculpties_time;
	}
	sessionp->mTotalTimeLoadingSculpties += total_loading_sculpties_time;
	return sessionp;
}
LLTexturePipelineTester::LLTextureTestSession::LLTextureTestSession()
{
	reset();
}
LLTexturePipelineTester::LLTextureTestSession::~LLTextureTestSession()
{
}
void LLTexturePipelineTester::LLTextureTestSession::reset()
{
	mTotalFetchingTime = 0.0f;
	mTotalGrayTime = 0.0f;
	mTotalStablizingTime = 0.0f;
	mStartTimeLoadingSculpties = 0.0f;
	mTotalTimeLoadingSculpties = 0.0f;
	mTotalBytesLoaded = 0;
	mTotalBytesLoadedFromCache = 0;
	mTotalBytesLoadedForLargeImage = 0;
	mTotalBytesLoadedForSculpties = 0;
	mInstantPerformanceListCounter = 0;
}
#endif
