/** 
 * @file lldrawpool.cpp
 * @brief LLDrawPool class implementation
 *
 * $LicenseInfo:firstyear=2002&license=viewerlgpl$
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
#include "lldrawpool.h"
#include "llvoavatar.h"
#include "llvovolume.h"
#include "llvolume.h"
#include "llrender.h"
#include "llfasttimer.h"
#include "llviewercontrol.h"
#include "lldrawable.h"
#include "lldrawpoolalpha.h"
#include "lldrawpoolavatar.h"
#include "lldrawpoolbump.h"
#include "lldrawpoolmaterials.h"
#include "lldrawpoolground.h"
#include "lldrawpoolsimple.h"
#include "lldrawpoolsky.h"
#include "lldrawpooltree.h"
#include "lldrawpoolterrain.h"
#include "lldrawpoolwater.h"
#include "llface.h"
#include "llgltfmateriallist.h"
#include "llviewerobjectlist.h"
#include "pipeline.h"
#include "llspatialpartition.h"
#include "llviewercamera.h"
#include "lldrawpoolwlsky.h"
#include "lldrawpoolgltfpbr.h"
#include "llglslshader.h"
#include "llviewertexture.h"
#include "llappviewer.h"
#include "llmeshrepository.h"
S32 LLDrawPool::sNumDrawPools = 0;
LLDrawPool *LLDrawPool::createPool(const U32 type, LLViewerTexture *tex0)
{
	LLDrawPool *poolp = NULL;
	switch (type)
	{
	case POOL_SIMPLE:
		poolp = new LLDrawPoolSimple();
		break;
	case POOL_GRASS:
		poolp = new LLDrawPoolGrass();
		break;
	case POOL_ALPHA_MASK:
		poolp = new LLDrawPoolAlphaMask();
		break;
	case POOL_FULLBRIGHT_ALPHA_MASK:
		poolp = new LLDrawPoolFullbrightAlphaMask();
		break;
	case POOL_FULLBRIGHT:
		poolp = new LLDrawPoolFullbright();
		break;
	case POOL_GLOW:
		poolp = new LLDrawPoolGlow();
		break;
	case POOL_ALPHA:
		poolp = new LLDrawPoolAlpha();
		break;
	case POOL_AVATAR:
		poolp = new LLDrawPoolAvatar();
		break;
	case POOL_TREE:
		poolp = new LLDrawPoolTree(tex0);
		break;
	case POOL_TERRAIN:
		poolp = new LLDrawPoolTerrain(tex0);
		break;
	case POOL_SKY:
		poolp = new LLDrawPoolSky();
		break;
	case POOL_VOIDWATER:
	case POOL_WATER:
		poolp = new LLDrawPoolWater();
		break;
	case POOL_GROUND:
		poolp = new LLDrawPoolGround();
		break;
	case POOL_BUMP:
		poolp = new LLDrawPoolBump();
		break;
	case POOL_MATERIALS:
		poolp = new LLDrawPoolMaterials();
		break;
	case POOL_WL_SKY:
		poolp = new LLDrawPoolWLSky();
		break;
	case POOL_GLTF_PBR:
	case POOL_GLTF_PBR_ALPHA_MASK:
		poolp = new LLDrawPoolGLTFPBR(type);
		break;
	default:
		LL_ERRS() << "Unknown draw pool type!" << LL_ENDL;
		return NULL;
	}
	llassert(poolp->mType == type);
	return poolp;
}
LLDrawPool::LLDrawPool(const U32 type)
{
	mType = type;
	sNumDrawPools++;
	mId = sNumDrawPools;
	mVertexShaderLevel = 0;
}
LLDrawPool::~LLDrawPool()
{
}
LLViewerTexture *LLDrawPool::getDebugTexture()
{
	return NULL;
}
void LLDrawPool::beginRenderPass( S32 pass )
{
}
S32	 LLDrawPool::getNumPasses()
{
	return 1;
}
void LLDrawPool::beginDeferredPass(S32 pass)
{
}
void LLDrawPool::endDeferredPass(S32 pass)
{
}
S32 LLDrawPool::getNumDeferredPasses()
{
	return 0;
}
void LLDrawPool::renderDeferred(S32 pass)
{
}
void LLDrawPool::beginPostDeferredPass(S32 pass)
{
}
void LLDrawPool::endPostDeferredPass(S32 pass)
{
}
S32 LLDrawPool::getNumPostDeferredPasses()
{
	return 0;
}
void LLDrawPool::renderPostDeferred(S32 pass)
{
}
void LLDrawPool::endRenderPass( S32 pass )
{
	gGL.getTexUnit(0)->activate();
}
void LLDrawPool::beginShadowPass(S32 pass)
{
}
void LLDrawPool::endShadowPass(S32 pass)
{
}
S32 LLDrawPool::getNumShadowPasses()
{
	return 0;
}
void LLDrawPool::renderShadow(S32 pass)
{
}
LLFacePool::LLFacePool(const U32 type)
: LLDrawPool(type)
{
	resetDrawOrders();
}
LLFacePool::~LLFacePool()
{
	destroy();
}
void LLFacePool::destroy()
{
	if (!mReferences.empty())
	{
		LL_INFOS() << mReferences.size() << " references left on deletion of draw pool!" << LL_ENDL;
	}
}
void LLFacePool::dirtyTextures(const std::set<LLViewerFetchedTexture*>& textures)
{
}
void LLFacePool::enqueue(LLFace* facep)
{
	mDrawFace.push_back(facep);
}
BOOL LLFacePool::addFace(LLFace *facep)
{
	addFaceReference(facep);
	return TRUE;
}
BOOL LLFacePool::removeFace(LLFace *facep)
{
	removeFaceReference(facep);
	vector_replace_with_last(mDrawFace, facep);
	return TRUE;
}
void LLFacePool::resetDrawOrders()
{
	mDrawFace.resize(0);
}
LLViewerTexture *LLFacePool::getTexture()
{
	return NULL;
}
void LLFacePool::removeFaceReference(LLFace *facep)
{
	S32 idx = facep->getReferenceIndex();
	if (idx != -1)
	{
		facep->setReferenceIndex(-1);
		std::vector<LLFace*>::iterator face_it(mReferences.begin() + idx);
		std::vector<LLFace*>::iterator iter = vector_replace_with_last(mReferences, face_it);
		if(iter != mReferences.end())
			(*iter)->setReferenceIndex(idx);
	}
}
void LLFacePool::addFaceReference(LLFace *facep)
{
	if (-1 == facep->getReferenceIndex())
	{
		facep->setReferenceIndex(mReferences.size());
		mReferences.push_back(facep);
	}
}
BOOL LLFacePool::verify() const
{
	BOOL ok = TRUE;
	for (std::vector<LLFace*>::const_iterator iter = mDrawFace.begin();
		 iter != mDrawFace.end(); iter++)
	{
		const LLFace* facep = *iter;
		if (facep->getPool() != this)
		{
			LL_INFOS() << "Face in wrong pool!" << LL_ENDL;
			facep->printDebugInfo();
			ok = FALSE;
		}
		else if (!facep->verify())
		{
			ok = FALSE;
		}
	}
	return ok;
}
void LLFacePool::printDebugInfo() const
{
	LL_INFOS() << "Pool " << this << " Type: " << getType() << LL_ENDL;
}
BOOL LLFacePool::LLOverrideFaceColor::sOverrideFaceColor = FALSE;
void LLFacePool::LLOverrideFaceColor::setColor(const LLColor4& color)
{
	gGL.diffuseColor4fv(color.mV);
}
void LLFacePool::LLOverrideFaceColor::setColor(const LLColor4U& color)
{
	gGL.diffuseColor4ubv(color.mV);
}
void LLFacePool::LLOverrideFaceColor::setColor(F32 r, F32 g, F32 b, F32 a)
{
	gGL.diffuseColor4f(r,g,b,a);
}
LLRenderPass::LLRenderPass(const U32 type)
: LLDrawPool(type)
{
}
LLRenderPass::~LLRenderPass()
{
}
LLDrawPool* LLRenderPass::instancePool()
{
#if LL_RELEASE_FOR_DOWNLOAD
	LL_WARNS() << "Attempting to instance a render pass.  Invalid operation." << LL_ENDL;
#else
	LL_ERRS() << "Attempting to instance a render pass.  Invalid operation." << LL_ENDL;
#endif
	return NULL;
}
void LLRenderPass::renderGroup(LLSpatialGroup* group, U32 type, U32 mask, BOOL texture)
{
	LLSpatialGroup::drawmap_elem_t& draw_info = group->mDrawMap[type];
	for (LLSpatialGroup::drawmap_elem_t::iterator k = draw_info.begin(); k != draw_info.end(); ++k)
	{
		LLDrawInfo *pparams = *k;
		if (pparams) {
			pushBatch(*pparams, mask, texture);
		}
	}
}
void LLRenderPass::renderTexture(U32 type, U32 mask)
{
	pushBatches(type, mask, TRUE);
}
void LLRenderPass::pushBatches(U32 type, U32 mask, BOOL texture, BOOL batch_textures)
{
	for (LLCullResult::drawinfo_iterator i = gPipeline.beginRenderMap(type); i != gPipeline.endRenderMap(type); ++i)
	{
		LLDrawInfo* pparams = *i;
		if (pparams)
		{
			pushBatch(*pparams, mask, texture, batch_textures);
		}
	}
}
void LLRenderPass::pushMaskBatches(U32 type, U32 mask, BOOL texture, BOOL batch_textures)
{
	for (LLCullResult::drawinfo_iterator i = gPipeline.beginRenderMap(type); i != gPipeline.endRenderMap(type); ++i)
	{
		LLDrawInfo* pparams = *i;
		if (pparams)
		{
			if (LLGLSLShader::sCurBoundShaderPtr)
			{
				LLGLSLShader::sCurBoundShaderPtr->setMinimumAlpha(pparams->mAlphaMaskCutoff);
			}
			else
			{
				gGL.setAlphaRejectSettings(LLRender::CF_GREATER, pparams->mAlphaMaskCutoff);
			}
			pushBatch(*pparams, mask, texture, batch_textures);
		}
	}
}
void LLRenderPass::applyModelMatrix(LLDrawInfo& params)
{
	if (params.mModelMatrix != gGLLastMatrix)
	{
		gGLLastMatrix = params.mModelMatrix;
		gGL.loadMatrix(gGLModelView);
		if (params.mModelMatrix)
		{
			llassert(gGL.getMatrixMode() == LLRender::MM_MODELVIEW);
			gGL.multMatrix(*params.mModelMatrix);
		}
		gPipeline.mMatrixOpCount++;
	}
}
namespace
{
bool allynTextureLoading(LLViewerTexture* tex)
{
	if (!tex || tex->isMissingAsset())
	{
		return false;
	}
	const LLUUID& id = tex->getID();
	if (id.isNull() || id == IMG_DEFAULT || id == IMG_DEFAULT_AVATAR || id == IMG_INVISIBLE)
	{
		return false;
	}
	if (!tex->hasGLTexture() || tex->getTexName() == 0)
	{
		return true;
	}
	return tex->getDiscardLevel() < 0;
}
bool allynStandIn(const LLViewerTexture* tex)
{
	if (!tex || tex->isMissingAsset())
	{
		return false;
	}
	const LLUUID& id = tex->getID();
	return id.isNull() || id == IMG_DEFAULT || id == IMG_DEFAULT_AVATAR;
}
bool allynRealTexture(const LLUUID& id, const LLUUID& material_id)
{
	if (id.isNull() || id == IMG_DEFAULT || id == IMG_DEFAULT_AVATAR || id == IMG_INVISIBLE)
	{
		return false;
	}
	if (material_id.notNull() && id == material_id)
	{
		return false;
	}
	return true;
}
bool allynBakeGone(LLViewerObject* obj, const LLUUID& id)
{
	if (!obj || !LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::isBakedImageId(id))
	{
		return false;
	}
	LLVOAvatar* av = obj->getAvatar();
	if (!av)
	{
		return false;
	}
	LLAvatarAppearanceDefines::EBakedTextureIndex idx = LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::assetIdToBakedTextureIndex(id);
	LLViewerTexture* baked = av->getBakedTexture((U8)idx);
	return baked && baked->isMissingAsset();
}
bool allynEntryPending(const LLTextureEntry* te, LLViewerObject* obj)
{
	if (!te)
	{
		return false;
	}
	const LLUUID& material_id = te->getGLTFMaterialId();
	const LLUUID& id = te->getID();
	if (allynBakeGone(obj, id))
	{
		return false;
	}
	if (allynRealTexture(id, material_id) || LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::isBakedImageId(id))
	{
		return true;
	}
	LLGLTFMaterial* gltf = te->getGLTFMaterial();
	if (!gltf)
	{
		return false;
	}
	const LLUUID& base = gltf->getTextureId(LLGLTFMaterial::BASE_COLOR);
	if (allynBakeGone(obj, base))
	{
		return false;
	}
	return allynRealTexture(base, material_id) || LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::isBakedImageId(base);
}
bool allynImagePendingCore(LLViewerTexture* tex, const LLTextureEntry* te, LLViewerObject* obj)
{
	if (tex && tex->isMissingAsset())
	{
		return false;
	}
	if (allynTextureLoading(tex))
	{
		return true;
	}
	return allynStandIn(tex) && allynEntryPending(te, obj);
}
void allynSetLoadingUniform(U32 bits)
{
	LLGLSLShader* shader = LLGLSLShader::sCurBoundShaderPtr;
	if (!shader)
	{
		return;
	}
	static const LLStaticHashedString kMask("allyn_loading");
	static const LLStaticHashedString kTime("allyn_time");
	shader->uniform1i(kMask, (S32)bits);
	shader->uniform1f(kTime, gFrameTimeSeconds);
}
struct AllynLoadState
{
	S32 frame;
	F32 shown;
	F32 first_seen;
	F32 loading_at;
	F32 at_appearance;
	F32 at_bakes;
	F32 at_geom;
	F32 at_faces;
	F32 at_ready;
	bool shown_once;
	bool hold;
	bool reported;
	bool rehold_block_logged;
	bool body_logged;
	bool soft_revealed;
	F32 revealed_at;
	F32 bar;
	S32 worn_seen;
	F32 worn_changed;
	bool valid;
};
static std::map<LLUUID, AllynLoadState> sAllynLoad;
struct AttachTraceState
{
	std::string stage;
	std::string geom;
	std::string skin;
	S32 faces_pending;
	S32 faces_decoding;
	S32 faces_ready;
	S32 lod;
	bool hold;
	bool shown_once;
	F32 stage_enter;
	F32 first_seen;
	bool valid;
};
static std::map<LLUUID, AttachTraceState> sAttachTrace;
static std::string attachTraceSkinState(const LLUUID& mesh_id)
{
	if (mesh_id.isNull())
	{
		return "none";
	}
	if (gMeshRepo.mSkinMap.find(mesh_id) != gMeshRepo.mSkinMap.end())
	{
		return "loaded";
	}
	LLMutexLock lock(gMeshRepo.mMeshMutex);
	if (gMeshRepo.mUnavailableSkins.count(mesh_id))
	{
		return "failed";
	}
	if (gMeshRepo.mLoadingSkins.count(mesh_id))
	{
		return "loading";
	}
	return "none";
}
static bool attachTraceMeshQueued(const LLVolumeParams& params)
{
	LLMutexLock lock(gMeshRepo.mMeshMutex);
	for (S32 detail = 0; detail < 4; ++detail)
	{
		LLMeshRepository::mesh_load_map::iterator it = gMeshRepo.mLoadingMeshes[detail].find(params);
		if (it != gMeshRepo.mLoadingMeshes[detail].end() && !it->second.empty())
		{
			return true;
		}
	}
	return false;
}
static void attachTraceOne(LLVOAvatar* av, LLViewerObject* obj, bool hold, bool shown_once, F32 waited, bool pending_attach)
{
	if (!av || !obj || obj->isDead() || obj->isHUDAttachment())
	{
		return;
	}
	LLVOVolume* vol = dynamic_cast<LLVOVolume*>(obj);
	const LLUUID& avatar_id = av->getID();
	const LLUUID& object_id = obj->getID();
	LLUUID mesh_id;
	std::string geom = "none";
	std::string skin = "none";
	S32 lod = -1;
	S32 faces_pending = 0;
	S32 faces_decoding = 0;
	S32 faces_ready = 0;
	S32 face_total = 0;
	bool is_mesh = false;
	if (pending_attach)
	{
		geom = "pending_attach";
	}
	else if (vol && vol->isMesh())
	{
		is_mesh = true;
		LLVolume* volume = vol->getVolume();
		lod = vol->getLOD();
		if (volume)
		{
			mesh_id = volume->getParams().getSculptID();
			if (volume->isMeshAssetLoaded() && volume->getNumVolumeFaces() > 0)
			{
				geom = "loaded";
			}
			else if (attachTraceMeshQueued(volume->getParams()))
			{
				geom = "loading";
			}
			else
			{
				geom = "waiting";
			}
		}
		skin = attachTraceSkinState(mesh_id);
	}
	else
	{
		geom = "non_mesh";
	}
	if (!pending_attach)
	{
		const S32 faces = llmin((S32)obj->getNumFaces(), (S32)obj->getNumTEs());
		for (S32 i = 0; i < faces; ++i)
		{
			++face_total;
			LLViewerTexture* face_tex = obj->getTEImage((U8)i);
			const LLTextureEntry* te = obj->getTE((U8)i);
			if (allynImagePendingCore(face_tex, te, obj))
			{
				++faces_pending;
				if (allynTextureLoading(face_tex))
				{
					++faces_decoding;
				}
			}
			else
			{
				++faces_ready;
			}
		}
	}
	std::string stage;
	if (pending_attach)
	{
		stage = "pending_attach";
	}
	else if (!is_mesh)
	{
		stage = "non_mesh";
	}
	else if (geom != "loaded")
	{
		stage = "geometry";
	}
	else if (skin == "loading" || skin == "none")
	{
		stage = "skin";
	}
	else if (skin == "failed")
	{
		stage = "skin_failed";
	}
	else if (faces_pending > 0)
	{
		stage = faces_decoding > 0 ? "texture_decode" : "textures";
	}
	else
	{
		stage = "ready";
	}
	AttachTraceState& tr = sAttachTrace[object_id];
	const bool first = !tr.valid;
	if (first)
	{
		tr.first_seen = gFrameTimeSeconds;
		tr.stage_enter = gFrameTimeSeconds;
		tr.valid = true;
	}
	const bool changed = first
		|| tr.stage != stage
		|| tr.geom != geom
		|| tr.skin != skin
		|| tr.faces_pending != faces_pending
		|| tr.faces_decoding != faces_decoding
		|| tr.lod != lod
		|| tr.hold != hold
		|| tr.shown_once != shown_once;
	if (changed)
	{
		const F32 dwell = gFrameTimeSeconds - tr.stage_enter;
		LL_INFOS("AttachTrace") << "[ATTACH_TRACE]"
			<< " avatar_id=" << avatar_id
			<< " object_id=" << object_id
			<< " mesh_id=" << mesh_id
			<< " event=" << (first ? "attach_seen" : "attach_state")
			<< " stage=" << stage
			<< " stage_before=" << (first ? "none" : tr.stage)
			<< " dwell_sec=" << dwell
			<< " waited=" << waited
			<< " geom=" << geom
			<< " skin=" << skin
			<< " lod=" << lod
			<< " faces_pending=" << faces_pending
			<< " faces_decoding=" << faces_decoding
			<< " faces_ready=" << faces_ready
			<< " faces_total=" << face_total
			<< " hold=" << (hold ? 1 : 0)
			<< " shown_once=" << (shown_once ? 1 : 0)
			<< LL_ENDL;
		if (!first && tr.stage != stage)
		{
			tr.stage_enter = gFrameTimeSeconds;
		}
		tr.stage = stage;
		tr.geom = geom;
		tr.skin = skin;
		tr.faces_pending = faces_pending;
		tr.faces_decoding = faces_decoding;
		tr.faces_ready = faces_ready;
		tr.lod = lod;
		tr.hold = hold;
		tr.shown_once = shown_once;
	}
	if (!pending_attach)
	{
		for (LLViewerObject::child_list_t::const_iterator it = obj->getChildren().begin(); it != obj->getChildren().end(); ++it)
		{
			attachTraceOne(av, it->get(), hold, shown_once, waited, false);
		}
	}
}
static void attachTraceAvatar(LLVOAvatar* av, AllynLoadState& st, bool hold, bool shown_once)
{
	if (!av)
	{
		return;
	}
	const F32 waited = gFrameTimeSeconds - st.first_seen;
	S32 mesh_wait = 0;
	S32 faces_pending = 0;
	S32 worn_mesh = 0;
	S32 worn_ready = 0;
	S32 worn_geom = 0;
	S32 worn_skin = 0;
	for (U32 i = 0; i < av->mAttachedObjectsVector.size(); ++i)
	{
		LLViewerObject* worn_obj = av->mAttachedObjectsVector[i].first;
		if (!worn_obj || worn_obj->isDead() || worn_obj->isHUDAttachment())
		{
			continue;
		}
		attachTraceOne(av, worn_obj, hold, shown_once, waited, false);
		LLVOVolume* vol = dynamic_cast<LLVOVolume*>(worn_obj);
		if (vol && vol->isMesh())
		{
			++worn_mesh;
			LLVolume* volume = vol->getVolume();
			const bool geom_ok = volume && volume->isMeshAssetLoaded() && volume->getNumVolumeFaces() > 0;
			if (!geom_ok)
			{
				++mesh_wait;
			}
			else
			{
				++worn_geom;
				const std::string skin = attachTraceSkinState(volume->getParams().getSculptID());
				if (skin == "loaded")
				{
					++worn_skin;
				}
			}
			const S32 faces = llmin((S32)worn_obj->getNumFaces(), (S32)worn_obj->getNumTEs());
			for (S32 f = 0; f < faces; ++f)
			{
				if (allynImagePendingCore(worn_obj->getTEImage((U8)f), worn_obj->getTE((U8)f), worn_obj))
				{
					++faces_pending;
				}
			}
			if (geom_ok && attachTraceSkinState(volume->getParams().getSculptID()) == "loaded")
			{
				bool tex_ok = true;
				for (S32 f = 0; f < faces; ++f)
				{
					if (allynImagePendingCore(worn_obj->getTEImage((U8)f), worn_obj->getTE((U8)f), worn_obj))
					{
						tex_ok = false;
						break;
					}
				}
				if (tex_ok)
				{
					++worn_ready;
				}
			}
		}
	}
	const S32 pending = (S32)av->mPendingAttachment.size();
	for (S32 i = 0; i < pending; ++i)
	{
		attachTraceOne(av, av->mPendingAttachment[i], hold, shown_once, waited, true);
	}
	const bool body_cloud = av->getIsCloud();
	const bool body_full = av->isFullyLoaded();
	if (!st.body_logged || shown_once != st.shown_once || hold != st.hold)
	{
		LL_INFOS("AttachTrace") << "[ATTACH_TRACE]"
			<< " avatar_id=" << av->getID()
			<< " object_id=" << LLUUID::null
			<< " mesh_id=" << LLUUID::null
			<< " event=body_compare"
			<< " body_cloud=" << (body_cloud ? 1 : 0)
			<< " body_fully_loaded=" << (body_full ? 1 : 0)
			<< " waited=" << waited
			<< " worn_mesh=" << worn_mesh
			<< " worn_geom=" << worn_geom
			<< " worn_skin=" << worn_skin
			<< " worn_ready=" << worn_ready
			<< " mesh_wait=" << mesh_wait
			<< " faces_pending=" << faces_pending
			<< " pending_attach=" << pending
			<< " hold=" << (hold ? 1 : 0)
			<< " shown_once=" << (shown_once ? 1 : 0)
			<< LL_ENDL;
		st.body_logged = true;
	}
	const bool needs_hold = mesh_wait > 0 || pending > 0 || faces_pending > 0 || worn_skin < worn_geom;
	if (shown_once && needs_hold)
	{
		if (!st.rehold_block_logged)
		{
			LL_INFOS("AttachTrace") << "[ATTACH_TRACE]"
				<< " avatar_id=" << av->getID()
				<< " object_id=" << LLUUID::null
				<< " mesh_id=" << LLUUID::null
				<< " event=shown_once_blocks_rehold"
				<< " waited=" << waited
				<< " worn_mesh=" << worn_mesh
				<< " worn_geom=" << worn_geom
				<< " worn_skin=" << worn_skin
				<< " worn_ready=" << worn_ready
				<< " mesh_wait=" << mesh_wait
				<< " faces_pending=" << faces_pending
				<< " pending_attach=" << pending
				<< " hold=" << (hold ? 1 : 0)
				<< " shown_once=1"
				<< LL_ENDL;
			st.rehold_block_logged = true;
		}
	}
	else
	{
		st.rehold_block_logged = false;
	}
}
static void allynHurry(LLViewerTexture* img, LLVOAvatar* av)
{
	if (!img || img->isMissingAsset())
	{
		return;
	}
	const LLUUID& id = img->getID();
	if (id.isNull() || id == IMG_DEFAULT || id == IMG_DEFAULT_AVATAR || id == IMG_INVISIBLE)
	{
		return;
	}
	if (img->hasGLTexture() && img->getDiscardLevel() >= 0)
	{
		return;
	}
	F32 area = 512.f * 512.f;
	if (av)
	{
		area = llmax(area, av->getPixelArea());
	}
	img->addTextureStats(area);
	LLViewerFetchedTexture* fetched = dynamic_cast<LLViewerFetchedTexture*>(img);
	if (!fetched)
	{
		return;
	}
	const S32 want = (av && av->isSelf()) ? LLGLTexture::BOOST_AVATAR_SELF : LLGLTexture::BOOST_AVATAR;
	if (fetched->getBoostLevel() < want)
	{
		fetched->setBoostLevel(want);
	}
}
static void allynHurryWornObject(LLVOAvatar* av, LLViewerObject* obj)
{
	if (!obj || obj->isDead() || obj->isHUDAttachment())
	{
		return;
	}
	LLVOVolume* vol = dynamic_cast<LLVOVolume*>(obj);
	if (vol && vol->isMesh())
	{
		LLVolume* volume = vol->getVolume();
		if (volume && !(volume->isMeshAssetLoaded() && volume->getNumVolumeFaces() > 0))
		{
			gMeshRepo.loadMesh(vol, volume->getParams(), vol->getLOD());
		}
	}
	const S32 faces = llmin((S32)obj->getNumFaces(), (S32)obj->getNumTEs());
	for (S32 f = 0; f < faces; ++f)
	{
		LLViewerTexture* face_tex = obj->getTEImage((U8)f);
		if (allynImagePendingCore(face_tex, obj->getTE((U8)f), obj))
		{
			allynHurry(face_tex, av);
		}
		if (vol)
		{
			LLTextureEntry* te = obj->getTE((U8)f);
			if (te && te->getMaterialParams().notNull())
			{
				LLMaterial* legacy = te->getMaterialParams().get();
				if (legacy)
				{
					if (legacy->getNormalID().notNull())
					{
						allynHurry(vol->getTENormalMap((U8)f), av);
					}
					if (legacy->getSpecularID().notNull())
					{
						allynHurry(vol->getTESpecularMap((U8)f), av);
					}
				}
			}
		}
	}
	for (LLViewerObject::child_list_t::const_iterator it = obj->getChildren().begin(); it != obj->getChildren().end(); ++it)
	{
		allynHurryWornObject(av, it->get());
	}
}
static void allynHurryAvatar(LLVOAvatar* av)
{
	if (!av || av->isDead())
	{
		return;
	}
	for (U32 i = 0; i < av->mAttachedObjectsVector.size(); ++i)
	{
		allynHurryWornObject(av, av->mAttachedObjectsVector[i].first);
	}
}
static void allynMark(F32& at, bool done, F32 waited)
{
	if (!done)
	{
		at = -1.f;
	}
	else if (at < 0.f)
	{
		at = waited;
	}
}
static std::string allynWhen(F32 at)
{
	if (at < 0.f)
	{
		return "nao";
	}
	return llformat("%.1f", at);
}
static std::string allynMissingBakes(U32 mask)
{
	static const char* names[] = {
		"cabeca", "tronco", "pernas", "olhos", "saia", "cabelo", "braco", "perna", "aux1", "aux2", "aux3"
	};
	std::string s;
	for (S32 i = 0; i < 11; ++i)
	{
		if (mask & (1u << i))
		{
			if (!s.empty())
			{
				s += ",";
			}
			s += names[i];
		}
	}
	if (s.empty())
	{
		s = "-";
	}
	return s;
}
static void allynCountBake(LLVOAvatar* av, LLAvatarAppearanceDefines::ETextureIndex idx, bool required, S32 slot, F32& done, F32& total, U32& missing, bool& appearance, bool& bakes)
{
	LLViewerTexture* img = av->getTEImage((U8)idx);
	if (!img)
	{
		if (required)
		{
			total += 3.f;
			appearance = false;
			bakes = false;
			missing |= 1u << slot;
		}
		return;
	}
	const LLUUID& id = img->getID();
	if (id == IMG_INVISIBLE)
	{
		return;
	}
	if (id.isNull() || id == IMG_DEFAULT || id == IMG_DEFAULT_AVATAR)
	{
		if (required)
		{
			total += 3.f;
			appearance = false;
			bakes = false;
			missing |= 1u << slot;
		}
		return;
	}
	total += 3.f;
	if (img->isMissingAsset() || (img->hasGLTexture() && img->getDiscardLevel() >= 0))
	{
		done += 3.f;
	}
	else
	{
		bakes = false;
		missing |= 1u << slot;
		allynHurry(img, av);
	}
}
static void allynCountWorn(LLVOAvatar* av, LLViewerObject* obj, F32& done, F32& total, bool& textures, S32& mesh_wait, S32& face_done, S32& face_total)
{
	if (!obj || obj->isDead() || obj->isHUDAttachment())
	{
		return;
	}
	total += 2.f;
	LLVOVolume* vol = dynamic_cast<LLVOVolume*>(obj);
	bool geom = true;
	if (vol && vol->isMesh())
	{
		LLVolume* volume = vol->getVolume();
		geom = volume && volume->isMeshAssetLoaded();
		if (!geom)
		{
			++mesh_wait;
		}
	}
	if (geom)
	{
		done += 2.f;
	}
	const S32 faces = llmin((S32)obj->getNumFaces(), (S32)obj->getNumTEs());
	for (S32 i = 0; i < faces; ++i)
	{
		total += 1.f;
		++face_total;
		LLViewerTexture* face_tex = obj->getTEImage((U8)i);
		if (allynImagePendingCore(face_tex, obj->getTE((U8)i), obj))
		{
			textures = false;
			allynHurry(face_tex, av);
		}
		else
		{
			done += 1.f;
			++face_done;
		}
	}
	for (LLViewerObject::child_list_t::const_iterator it = obj->getChildren().begin(); it != obj->getChildren().end(); ++it)
	{
		allynCountWorn(av, it->get(), done, total, textures, mesh_wait, face_done, face_total);
	}
}
static void allynRefreshAvatarLoad(LLVOAvatar* av)
{
	AllynLoadState& st = sAllynLoad[av->getID()];
	const S32 frame = LLDrawable::getCurrentFrame();
	if (!st.valid)
	{
		st.shown = 0.f;
		st.first_seen = gFrameTimeSeconds;
		st.loading_at = gFrameTimeSeconds;
		st.at_appearance = -1.f;
		st.at_bakes = -1.f;
		st.at_geom = -1.f;
		st.at_faces = -1.f;
		st.at_ready = -1.f;
		st.shown_once = false;
		st.hold = false;
		st.reported = false;
		st.rehold_block_logged = false;
		st.body_logged = false;
		st.soft_revealed = false;
		st.revealed_at = -1.f;
		st.bar = -1.f;
		st.worn_seen = -1;
		st.worn_changed = st.first_seen;
		st.frame = -1;
		st.valid = true;
	}
	if (st.frame == frame)
	{
		return;
	}
	st.frame = frame;
	if (st.shown_once)
	{
		S32 re_mesh_wait = 0;
		S32 re_face_pending = 0;
		S32 re_worn = 0;
		for (U32 i = 0; i < av->mAttachedObjectsVector.size(); ++i)
		{
			LLViewerObject* worn_obj = av->mAttachedObjectsVector[i].first;
			if (!worn_obj || worn_obj->isDead() || worn_obj->isHUDAttachment())
			{
				continue;
			}
			++re_worn;
			LLVOVolume* vol = dynamic_cast<LLVOVolume*>(worn_obj);
			if (vol && vol->isMesh())
			{
				LLVolume* volume = vol->getVolume();
				if (!(volume && volume->isMeshAssetLoaded() && volume->getNumVolumeFaces() > 0))
				{
					++re_mesh_wait;
				}
			}
			const S32 faces = llmin((S32)worn_obj->getNumFaces(), (S32)worn_obj->getNumTEs());
			for (S32 f = 0; f < faces; ++f)
			{
				if (allynImagePendingCore(worn_obj->getTEImage((U8)f), worn_obj->getTE((U8)f), worn_obj))
				{
					++re_face_pending;
				}
			}
		}
		const S32 re_pending = (S32)av->mPendingAttachment.size();
		const F32 re_waited = gFrameTimeSeconds - st.first_seen;
		const F32 since_reveal = st.revealed_at < 0.f ? 0.f : (gFrameTimeSeconds - st.revealed_at);
		const bool incomplete = re_mesh_wait > 0 || re_pending > 0 || (!st.soft_revealed && re_face_pending > 0);
		const bool can_rehold = incomplete && re_waited < 90.f && since_reveal >= 1.f;
		if (re_mesh_wait > 0 || re_face_pending > 0)
		{
			allynHurryAvatar(av);
		}
		if (!can_rehold)
		{
			attachTraceAvatar(av, st, false, true);
			st.hold = false;
			st.bar = -1.f;
			return;
		}
		LL_INFOS("AllynLoad") << av->getFullname()
			<< " rehold waited=" << re_waited
			<< " malha=" << re_mesh_wait
			<< " faces_pend=" << re_face_pending
			<< " worn=" << re_worn
			<< " pending=" << re_pending
			<< LL_ENDL;
		st.shown_once = false;
		st.reported = false;
		st.rehold_block_logged = false;
		st.soft_revealed = false;
		st.revealed_at = -1.f;
		st.loading_at = gFrameTimeSeconds;
		st.hold = true;
		st.bar = st.shown > 0.f ? st.shown : 0.1f;
		attachTraceAvatar(av, st, true, false);
		return;
	}
	F32 done = 0.f;
	F32 total = 0.f;
	bool textures = true;
	bool appearance = true;
	bool bakes_ready = true;
	U32 missing = 0;
	S32 mesh_wait = 0;
	S32 face_done = 0;
	S32 face_total = 0;
	S32 bake_done = 0;
	S32 bake_total = 0;
	const LLAvatarAppearanceDefines::ETextureIndex bakes[] = {
		LLAvatarAppearanceDefines::TEX_HEAD_BAKED,
		LLAvatarAppearanceDefines::TEX_UPPER_BAKED,
		LLAvatarAppearanceDefines::TEX_LOWER_BAKED,
		LLAvatarAppearanceDefines::TEX_EYES_BAKED,
		LLAvatarAppearanceDefines::TEX_SKIRT_BAKED,
		LLAvatarAppearanceDefines::TEX_HAIR_BAKED,
		LLAvatarAppearanceDefines::TEX_LEFT_ARM_BAKED,
		LLAvatarAppearanceDefines::TEX_LEFT_LEG_BAKED,
		LLAvatarAppearanceDefines::TEX_AUX1_BAKED,
		LLAvatarAppearanceDefines::TEX_AUX2_BAKED,
		LLAvatarAppearanceDefines::TEX_AUX3_BAKED
	};
	for (U32 i = 0; i < sizeof(bakes) / sizeof(bakes[0]); ++i)
	{
		const bool required = bakes[i] == LLAvatarAppearanceDefines::TEX_HEAD_BAKED
			|| bakes[i] == LLAvatarAppearanceDefines::TEX_UPPER_BAKED
			|| bakes[i] == LLAvatarAppearanceDefines::TEX_LOWER_BAKED;
		const F32 before = done;
		const F32 before_total = total;
		allynCountBake(av, bakes[i], required, (S32)i, done, total, missing, appearance, bakes_ready);
		if (total > before_total)
		{
			++bake_total;
			if (done > before)
			{
				++bake_done;
			}
		}
	}
	S32 worn = 0;
	for (U32 i = 0; i < av->mAttachedObjectsVector.size(); ++i)
	{
		LLViewerObject* worn_obj = av->mAttachedObjectsVector[i].first;
		if (!worn_obj || worn_obj->isDead() || worn_obj->isHUDAttachment())
		{
			continue;
		}
		++worn;
		allynCountWorn(av, worn_obj, done, total, textures, mesh_wait, face_done, face_total);
	}
	const S32 pending = (S32)av->mPendingAttachment.size();
	total += 2.f * (F32)pending;
	const F32 now = gFrameTimeSeconds;
	const F32 waited = now - st.first_seen;
	if (worn != st.worn_seen)
	{
		st.worn_seen = worn;
		st.worn_changed = now;
	}
	const bool geom = mesh_wait == 0 && pending == 0;
	const bool parts_ready = appearance && bakes_ready && geom;
	const bool worn_stable = (now - st.worn_changed) >= 1.f;
	const bool await_attachments = !av->isSelf() && worn == 0 && pending == 0 && waited < 12.f;
	const bool complete = parts_ready && textures && worn_stable && !await_attachments;
	const bool almost = parts_ready && worn_stable && !await_attachments
		&& mesh_wait == 0 && pending == 0 && waited >= 45.f
		&& face_total > 0 && face_done * 10 >= face_total * 9;
	const bool showable = complete || almost;
	allynMark(st.at_appearance, appearance, waited);
	allynMark(st.at_bakes, bakes_ready, waited);
	allynMark(st.at_geom, geom, waited);
	allynMark(st.at_faces, textures, waited);
	allynMark(st.at_ready, complete, waited);
	const bool past = waited > 90.f;
	const bool still = !showable && !past;
	if (still)
	{
		st.loading_at = now;
	}
	const F32 delay = 3.f;
	const F32 since = now - st.loading_at;
	const bool settled = since > delay || (textures && since > 1.f);
	if (!still && (settled || past))
	{
		LL_INFOS("AllynLoad") << av->getFullname()
			<< " revela waited=" << waited
			<< " bom=" << bake_done << "/" << bake_total
			<< " malha=" << mesh_wait
			<< " faces=" << face_done << "/" << face_total
			<< " worn=" << worn
			<< " pending=" << pending
			<< " falta=" << allynMissingBakes(missing)
			<< " aparencia=" << allynWhen(st.at_appearance)
			<< " bakes=" << allynWhen(st.at_bakes)
			<< " geometria=" << allynWhen(st.at_geom)
			<< " texturas=" << allynWhen(st.at_faces)
			<< " pronto=" << allynWhen(st.at_ready)
			<< (past && !showable ? " limite" : (almost && !complete ? " quase" : ""))
			<< LL_ENDL;
		attachTraceAvatar(av, st, false, true);
		st.shown_once = true;
		st.soft_revealed = almost && !complete;
		st.revealed_at = now;
		st.hold = false;
		st.bar = -1.f;
		return;
	}
	if (!st.hold)
	{
		LL_INFOS("AllynLoad") << av->getFullname()
			<< " segura waited=" << waited
			<< " bom=" << bake_done << "/" << bake_total
			<< " malha=" << mesh_wait
			<< " faces=" << face_done << "/" << face_total
			<< " worn=" << worn
			<< " pending=" << pending
			<< " falta=" << allynMissingBakes(missing)
			<< LL_ENDL;
	}
	if (still && waited > 20.f && !st.reported)
	{
		st.reported = true;
		LL_INFOS("AllynLoad") << av->getFullname()
			<< " ainda waited=" << waited
			<< " bom=" << bake_done << "/" << bake_total
			<< " malha=" << mesh_wait
			<< " faces=" << face_done << "/" << face_total
			<< " worn=" << worn
			<< " pending=" << pending
			<< " falta=" << allynMissingBakes(missing)
			<< " aparencia=" << allynWhen(st.at_appearance)
			<< " bakes=" << allynWhen(st.at_bakes)
			<< " geometria=" << allynWhen(st.at_geom)
			<< " texturas=" << allynWhen(st.at_faces)
			<< " pronto=" << allynWhen(st.at_ready)
			<< LL_ENDL;
	}
	const F32 parts = total <= 0.f ? 1.f : done / total;
	const F32 delay_frac = still ? 0.f : llclamp(since / delay, 0.f, 1.f);
	st.shown = llmax(st.shown, llmin(parts * 0.9f + 0.1f * delay_frac, 0.99f));
	st.hold = true;
	st.bar = st.shown;
	attachTraceAvatar(av, st, true, false);
}
}
bool allynImagePending(LLViewerTexture* tex, LLFace* face)
{
	const LLTextureEntry* te = NULL;
	LLViewerObject* obj = NULL;
	if (face && face->getViewerObject())
	{
		obj = face->getViewerObject();
		te = face->getTextureEntry();
	}
	return allynImagePendingCore(tex, te, obj);
}
F32 allynAvatarLoadBar(LLVOAvatar* av)
{
	if (!av || av->isDead() || av->mIsDummy || av->isUIAvatar())
	{
		return -1.f;
	}
	allynRefreshAvatarLoad(av);
	std::map<LLUUID, AllynLoadState>::iterator it = sAllynLoad.find(av->getID());
	if (it == sAllynLoad.end() || !it->second.hold)
	{
		return -1.f;
	}
	return it->second.bar;
}
bool allynAvatarHoldsLoad(LLVOAvatar* av)
{
	return allynAvatarLoadBar(av) >= 0.f;
}
void allynMarkTextureLoading(LLViewerTexture* tex, bool force)
{
	allynSetLoadingUniform((force || allynTextureLoading(tex)) ? 1u : 0u);
}
U32 allynMarkTextureLoading(const LLDrawInfo& params)
{
	const LLTextureEntry* te = NULL;
	LLViewerObject* obj = NULL;
	if (params.mFace && params.mFace->getViewerObject())
	{
		obj = params.mFace->getViewerObject();
		te = params.mFace->getTextureEntry();
	}
	if (obj && obj->isAttachment() && !obj->isHUDAttachment())
	{
		LLVOAvatar* av = obj->getAvatar();
		if (av)
		{
			if (allynAvatarHoldsLoad(av))
			{
				allynSetLoadingUniform(0xFFFF);
				return 0xFFFF;
			}
			allynSetLoadingUniform(0);
			return 0;
		}
	}
	U32 bits = 0;
	if (params.mTextureList.size() > 1)
	{
		U32 n = (U32)params.mTextureList.size();
		if (n > 16)
		{
			n = 16;
		}
		for (U32 i = 0; i < n; ++i)
		{
			if (allynImagePendingCore(params.mTextureList[i].get(), te, obj))
			{
				bits |= 1u << i;
			}
		}
	}
	else if (allynImagePendingCore(params.mTexture.get(), te, obj))
	{
		bits = 1u;
	}
	allynSetLoadingUniform(bits);
	return bits;
}
void LLRenderPass::pushBatch(LLDrawInfo& params, U32 mask, BOOL texture, BOOL batch_textures)
{
	if (LLGLSLShader::sCurBoundShaderPtr)
	{
		LLPBRGraphics::bindDraw(LLGLSLShader::sCurBoundShaderPtr, params.mFace);
	}
	applyModelMatrix(params);
	bool tex_setup = false;
	if (texture)
	{
		if (batch_textures && params.mTextureList.size() > 1)
		{
			for (U32 i = 0; i < params.mTextureList.size(); ++i)
			{
				if (params.mTextureList[i].notNull())
				{
					gGL.getTexUnit(i)->bind(params.mTextureList[i], TRUE);
				}
			}
		}
		else
		{
			if (params.mTexture.notNull())
			{
				params.mTexture->addTextureStats(params.mVSize);
				gGL.getTexUnit(0)->bind(params.mTexture, TRUE) ;
				if (params.mTextureMatrix)
				{
					tex_setup = true;
					gGL.getTexUnit(0)->activate();
					gGL.matrixMode(LLRender::MM_TEXTURE);
					gGL.loadMatrix(*params.mTextureMatrix);
					gPipeline.mTextureMatrixOps++;
				}
			}
			else
			{
				gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
			}
		}
	}
	const U32 allyn_bits = allynMarkTextureLoading(params);
	if (params.mVertexBuffer.notNull())
	{
		if (params.mGroup)
		{
			params.mGroup->rebuildMesh();
		}
		params.mVertexBuffer->setBuffer(mask);
		if (allyn_bits)
		{
			LLGLEnable<GL_BLEND> allyn_blend;
			gGL.setSceneBlendType(LLRender::BT_ALPHA);
			params.mVertexBuffer->drawRange(params.mDrawMode, params.mStart, params.mEnd, params.mCount, params.mOffset);
		}
		else
		{
			params.mVertexBuffer->drawRange(params.mDrawMode, params.mStart, params.mEnd, params.mCount, params.mOffset);
		}
		gPipeline.addTrianglesDrawn(params.mCount, params.mDrawMode);
	}
	if (tex_setup)
	{
		gGL.loadIdentity();
		gGL.matrixMode(LLRender::MM_MODELVIEW);
	}
}
void LLRenderPass::renderGroups(U32 type, U32 mask, BOOL texture)
{
	gPipeline.renderGroups(this, type, mask, texture);
}
