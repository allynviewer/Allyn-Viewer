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
#include "llviewerregion.h"
#include "lldrawpoolwlsky.h"
#include "lldrawpoolgltfpbr.h"
#include "llglslshader.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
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
bool allynIdStillLoading(const LLUUID& id)
{
	LLViewerFetchedTexture* fetched = gTextureList.findImage(id, TEX_LIST_STANDARD);
	if (!fetched || fetched->isMissingAsset())
	{
		return false;
	}
	if (fetched->hasGLTexture() && fetched->getTexName() != 0 && fetched->getDiscardLevel() >= 0)
	{
		return false;
	}
	return true;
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
		return allynIdStillLoading(id);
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
	if (!(allynRealTexture(base, material_id) || LLAvatarAppearanceDefines::LLAvatarAppearanceDictionary::isBakedImageId(base)))
	{
		return false;
	}
	return allynIdStillLoading(base);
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
static void allynAccumulateBox(const LLMatrix4a& mat, const LLVector4a& mn, const LLVector4a& mx, LLVector3& bmin, LLVector3& bmax, bool& any)
{
	const F32* a = mn.getF32ptr();
	const F32* b = mx.getF32ptr();
	for (S32 c = 0; c < 8; ++c)
	{
		LLVector4a corner;
		corner.set((c & 1) ? b[0] : a[0], (c & 2) ? b[1] : a[1], (c & 4) ? b[2] : a[2]);
		LLVector4a out;
		mat.affineTransform(corner, out);
		LLVector3 p(out.getF32ptr());
		if (!any)
		{
			bmin = p;
			bmax = p;
			any = true;
		}
		else
		{
			for (S32 i = 0; i < 3; ++i)
			{
				bmin.mV[i] = llmin(bmin.mV[i], p.mV[i]);
				bmax.mV[i] = llmax(bmax.mV[i], p.mV[i]);
			}
		}
	}
}
static void allynPickSpan(const LLVector3& bmin, const LLVector3& bmax, F32& bottom, F32& span_h, F32& axis)
{
	LLVector3 ext = bmax - bmin;
	S32 ax = VZ;
	F32 len = ext.mV[VZ];
	if (ext.mV[VX] > len && ext.mV[VX] > ext.mV[VZ] * 1.35f)
	{
		ax = VX;
		len = ext.mV[VX];
	}
	if (ext.mV[VY] > len && ext.mV[VY] > ext.mV[VZ] * 1.35f)
	{
		ax = VY;
		len = ext.mV[VY];
	}
	if (len < 0.04f)
	{
		len = 0.04f;
	}
	bottom = bmin.mV[ax];
	span_h = len;
	axis = (F32)ax;
}
static bool allynMeshSpan(LLViewerObject* obj, F32& bottom, F32& span_h, F32& axis)
{
	LLVOVolume* vol = dynamic_cast<LLVOVolume*>(obj);
	if (!vol)
	{
		return false;
	}
	LLVolume* volume = vol->getVolume();
	if (!volume)
	{
		return false;
	}
	LLMatrix4a mat;
	if (vol->isRiggedMesh())
	{
		const LLMeshSkinInfo* skin = vol->getSkinInfo();
		if (!skin)
		{
			return false;
		}
		mat.loadu(skin->mBindShapeMatrix);
	}
	else if (vol->mDrawable && vol->mDrawable->isState(LLDrawable::ANIMATED_CHILD))
	{
		mat.setIdentity();
		mat.applyScale_affine(vol->mDrawable->getScale());
	}
	else if (vol->mDrawable)
	{
		mat = vol->getRelativeXform();
	}
	else
	{
		return false;
	}
	bool any = false;
	LLVector3 bmin;
	LLVector3 bmax;
	S32 n = volume->getNumVolumeFaces();
	for (S32 i = 0; i < n; ++i)
	{
		const LLVolumeFace& face = volume->getVolumeFace(i);
		if (!face.mExtents || face.mNumVertices < 3)
		{
			continue;
		}
		allynAccumulateBox(mat, face.mExtents[0], face.mExtents[1], bmin, bmax, any);
	}
	if (!any)
	{
		return false;
	}
	allynPickSpan(bmin, bmax, bottom, span_h, axis);
	return true;
}
static bool allynExtentSpan(const LLVector4a& emin, const LLVector4a& emax, LLViewerObject* probe, F32& bottom, F32& span_h, F32& axis)
{
	LLVector3 bmin(emin.getF32ptr());
	LLVector3 bmax(emax.getF32ptr());
	LLVector3 ext = bmax - bmin;
	if (ext.magVecSquared() < 1.e-6f)
	{
		return false;
	}
	bool active = probe && probe->mDrawable && probe->mDrawable->isActive();
	if (!active && probe && probe->getRegion())
	{
		LLVector3 origin = probe->getRegion()->getOriginAgent();
		bmin -= origin;
		bmax -= origin;
	}
	allynPickSpan(bmin, bmax, bottom, span_h, axis);
	return true;
}
void allynSetLoadingUniform(U32 bits, LLViewerObject* obj, const LLVector4a* emin = NULL, const LLVector4a* emax = NULL, LLViewerObject* probe = NULL)
{
	LLGLSLShader* shader = LLGLSLShader::sCurBoundShaderPtr;
	if (!shader)
	{
		return;
	}
	static const LLStaticHashedString kMask("allyn_loading");
	static const LLStaticHashedString kTime("allyn_time");
	shader->uniform1i(kMask, (S32)bits);
	if (!bits)
	{
		return;
	}
	shader->uniform1f(kTime, gFrameTimeSeconds);
	static const LLStaticHashedString kCam("allyn_cam");
	static const LLStaticHashedString kSpan("allyn_span");
	F32 span_h = 1.f;
	F32 bottom = -0.5f;
	F32 axis = 2.f;
	F32 cam_h = 1.f;
	LLVector3 cam = LLViewerCamera::getInstance()->getOrigin();
	F32 obj_bottom = bottom;
	F32 obj_span = span_h;
	F32 obj_axis = axis;
	F32 ext_bottom = bottom;
	F32 ext_span = span_h;
	F32 ext_axis = axis;
	bool have_obj = false;
	bool have_ext = false;
	if (obj && obj->isAvatar())
	{
		bottom = -0.95f;
		span_h = 1.9f;
		axis = 2.f;
	}
	else
	{
		if (obj)
		{
			have_obj = allynMeshSpan(obj, obj_bottom, obj_span, obj_axis);
		}
		if (emin && emax)
		{
			have_ext = allynExtentSpan(*emin, *emax, probe ? probe : obj, ext_bottom, ext_span, ext_axis);
		}
		if (have_obj && have_ext)
		{
			if (ext_span > obj_span * 1.35f)
			{
				bottom = ext_bottom;
				span_h = ext_span;
				axis = ext_axis;
			}
			else
			{
				bottom = obj_bottom;
				span_h = obj_span;
				axis = obj_axis;
			}
		}
		else if (have_ext)
		{
			bottom = ext_bottom;
			span_h = ext_span;
			axis = ext_axis;
		}
		else if (have_obj)
		{
			bottom = obj_bottom;
			span_h = obj_span;
			axis = obj_axis;
		}
	}
	LLViewerObject* cam_src = obj ? obj : probe;
	if (cam_src)
	{
		F32 sz = cam_src->getScale().mV[VZ];
		cam_h = sz < 0.05f ? 0.05f : sz;
		if (cam_src->mDrawable && cam_src->mDrawable->isActive())
		{
			F32 dist = cam_h < 1.f ? 4.f : cam_h * 4.f;
			cam.set(0.f, -dist, 0.f);
		}
	}
	shader->uniform3f(kCam, cam.mV[0], cam.mV[1], cam.mV[2]);
	shader->uniform3f(kSpan, bottom, span_h, axis);
}
struct AllynLoadState
{
	F32 last_refresh;
	F32 next_hurry;
	S32 hurry_count;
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
static void allynHurry(LLViewerTexture* img, LLVOAvatar* av)
{
	if (!img || !av || !av->isSelf() || img->isMissingAsset())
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
	LLViewerFetchedTexture* fetched = dynamic_cast<LLViewerFetchedTexture*>(img);
	if (!fetched)
	{
		return;
	}
	if (fetched->getBoostLevel() < LLGLTexture::BOOST_AVATAR_BAKED_SELF)
	{
		fetched->setBoostLevel(LLGLTexture::BOOST_AVATAR_BAKED_SELF);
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
static void allynCountWorn(LLVOAvatar* av, LLViewerObject* obj, F32& done, F32& total, bool& textures, S32& mesh_wait, S32& mesh_total, S32& face_done, S32& face_total)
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
		++mesh_total;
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
		}
		else
		{
			done += 1.f;
			++face_done;
		}
	}
	for (LLViewerObject::child_list_t::const_iterator it = obj->getChildren().begin(); it != obj->getChildren().end(); ++it)
	{
		allynCountWorn(av, it->get(), done, total, textures, mesh_wait, mesh_total, face_done, face_total);
	}
}
static void allynRefreshAvatarLoad(LLVOAvatar* av)
{
	AllynLoadState& st = sAllynLoad[av->getID()];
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
		st.last_refresh = -1000.f;
		st.next_hurry = 0.f;
		st.hurry_count = 0;
		st.valid = true;
	}
	const F32 interval = st.shown_once ? 0.5f : 0.1f;
	if (gFrameTimeSeconds - st.last_refresh < interval)
	{
		return;
	}
	st.last_refresh = gFrameTimeSeconds;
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
		if (re_worn != st.worn_seen)
		{
			st.first_seen = gFrameTimeSeconds;
			st.hurry_count = 0;
			st.next_hurry = 0.f;
			st.soft_revealed = false;
			st.worn_seen = re_worn;
		}
		const S32 re_pending = (S32)av->mPendingAttachment.size();
		const F32 re_waited = gFrameTimeSeconds - st.first_seen;
		const F32 since_reveal = st.revealed_at < 0.f ? 0.f : (gFrameTimeSeconds - st.revealed_at);
		const bool incomplete = re_pending > 0
			|| (!st.soft_revealed && (re_mesh_wait > 0 || re_face_pending > 0));
		const bool can_rehold = incomplete && re_waited < 90.f && since_reveal >= 1.f;
		if ((re_mesh_wait > 0 || re_face_pending > 0)
			&& gFrameTimeSeconds >= st.next_hurry && st.hurry_count < 6)
		{
			allynHurryAvatar(av);
			st.next_hurry = gFrameTimeSeconds + 5.f * (F32)(1 << st.hurry_count);
			++st.hurry_count;
		}
		if (!can_rehold)
		{
			st.hold = false;
			st.bar = -1.f;
			return;
		}
		st.shown_once = false;
		st.reported = false;
		st.rehold_block_logged = false;
		st.soft_revealed = false;
		st.revealed_at = -1.f;
		st.loading_at = gFrameTimeSeconds;
		st.hold = true;
		st.bar = st.shown > 0.f ? st.shown : 0.1f;
		return;
	}
	F32 done = 0.f;
	F32 total = 0.f;
	bool textures = true;
	bool appearance = true;
	bool bakes_ready = true;
	U32 missing = 0;
	S32 mesh_wait = 0;
	S32 mesh_total = 0;
	S32 face_done = 0;
	S32 face_total = 0;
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
		allynCountBake(av, bakes[i], required, (S32)i, done, total, missing, appearance, bakes_ready);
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
		allynCountWorn(av, worn_obj, done, total, textures, mesh_wait, mesh_total, face_done, face_total);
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
	const S32 mesh_have = mesh_total - mesh_wait;
	const bool geom = mesh_wait == 0 && pending == 0;
	const bool geom_soft = pending == 0 && mesh_total > 0
		&& ((waited >= 15.f && mesh_have * 2 >= mesh_total)
			|| (waited >= 30.f && mesh_have * 4 >= mesh_total * 3)
			|| (waited >= 45.f && mesh_have > 0));
	const bool geom_ok = geom || geom_soft;
	const bool parts_ready = appearance && bakes_ready && geom_ok;
	const bool worn_stable = (now - st.worn_changed) >= 1.f;
	const bool await_attachments = !av->isSelf() && worn == 0 && pending == 0 && waited < 12.f;
	const bool complete = appearance && bakes_ready && geom && textures && worn_stable && !await_attachments;
	const bool almost = parts_ready && worn_stable && !await_attachments
		&& pending == 0 && face_total > 0
		&& ((waited >= 25.f && face_done * 10 >= face_total * 7)
			|| (waited >= 40.f && face_done * 2 >= face_total));
	const bool showable = complete || almost;
	allynMark(st.at_appearance, appearance, waited);
	allynMark(st.at_bakes, bakes_ready, waited);
	allynMark(st.at_geom, geom_ok, waited);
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
		st.shown_once = true;
		st.soft_revealed = almost && !complete;
		st.revealed_at = now;
		st.hold = false;
		st.bar = -1.f;
		return;
	}
	const F32 parts = total <= 0.f ? 1.f : done / total;
	const F32 delay_frac = still ? 0.f : llclamp(since / delay, 0.f, 1.f);
	st.shown = llmax(st.shown, llmin(parts * 0.9f + 0.1f * delay_frac, 0.99f));
	st.hold = true;
	st.bar = st.shown;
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
	if (av && av->isDead())
	{
		sAllynLoad.erase(av->getID());
		return -1.f;
	}
	if (!av || av->mIsDummy || av->isUIAvatar())
	{
		return -1.f;
	}
	if (!av->isSelf() && av->isBeyondDrawDistance())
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
bool allynAvatarHoldsLoadCached(LLVOAvatar* av)
{
	if (av && av->isDead())
	{
		sAllynLoad.erase(av->getID());
		return false;
	}
	if (!av || av->mIsDummy || av->isUIAvatar())
	{
		return false;
	}
	std::map<LLUUID, AllynLoadState>::iterator it = sAllynLoad.find(av->getID());
	return it != sAllynLoad.end() && it->second.hold;
}
void allynMarkTextureLoading(LLViewerTexture* tex, bool force, LLViewerObject* obj)
{
	allynSetLoadingUniform((force || allynTextureLoading(tex)) ? 1u : 0u, obj);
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
	U32 bits = 0;
	bool allyn_hold = false;
	if (obj && obj->isAttachment() && !obj->isHUDAttachment())
	{
		LLVOAvatar* allyn_av = obj->getAvatar();
		allyn_hold = allyn_av && allynAvatarHoldsLoadCached(allyn_av);
	}
	if (allyn_hold)
	{
		U32 n = (U32)params.mTextureList.size();
		if (n > 16)
		{
			n = 16;
		}
		if (n > 1)
		{
			bits = n >= 16 ? 0xFFFFu : ((1u << n) - 1u);
		}
		else
		{
			bits = 1u;
		}
	}
	else if (params.mTextureList.size() > 1)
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
	LLViewerObject* probe = obj;
	LLSpatialGroup* group = params.mGroup.get();
	if (!probe && group && group->getElementCount() > 0)
	{
		LLDrawable* drawable = (LLDrawable*)(*group->getDataBegin())->getDrawable();
		if (drawable)
		{
			probe = drawable->getVObj();
		}
	}
	allynSetLoadingUniform(bits, obj, &params.mExtents[0], &params.mExtents[1], probe);
	return bits;
}
void LLRenderPass::pushBatch(LLDrawInfo& params, U32 mask, BOOL texture, BOOL batch_textures)
{
	applyModelMatrix(params);
	bool tex_setup = false;
	if (texture)
	{
		if (batch_textures && params.mTextureList.size() > 1)
		{
			for (U32 i = 0; i < params.mTextureList.size(); ++i)
			{
				LLViewerTexture* tex = params.mTextureList[i].get();
				if (tex && tex->isMissingAsset())
				{
					tex = LLViewerFetchedTexture::sWhiteImagep.get();
					if (!tex)
					{
						tex = LLViewerFetchedTexture::sDefaultImagep.get();
					}
				}
				if (tex)
				{
					gGL.getTexUnit(i)->bind(tex, TRUE);
				}
			}
		}
		else
		{
			LLViewerTexture* tex = params.mTexture.get();
			if (tex && tex->isMissingAsset())
			{
				tex = LLViewerFetchedTexture::sWhiteImagep.get();
				if (!tex)
				{
					tex = LLViewerFetchedTexture::sDefaultImagep.get();
				}
			}
			if (tex)
			{
				params.mTexture->addTextureStats(params.mVSize);
				gGL.getTexUnit(0)->bind(tex, TRUE) ;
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
	if (LLGLSLShader::sCurBoundShaderPtr)
	{
		LLPBRGraphics::bindDraw(LLGLSLShader::sCurBoundShaderPtr, params.mFace);
	}
	{
		static U32 pink_tex_logs = 0;
		static U32 pink_obj_logs = 0;
		LLGLSLShader* shader = LLGLSLShader::sCurBoundShaderPtr;
		LLFace* face = params.mFace;
		U8 idx_face = face ? face->getTextureIndex() : 255;
		S32 channels = shader ? shader->mFeatures.mIndexedTextureChannels : 0;
		bool indexed = channels > 1;
		bool bad_idx = indexed && (idx_face >= (U8)channels);
		bool missing = params.mTexture.notNull() && params.mTexture->isMissingAsset();
		LLUUID obj_id;
		U32 pool = 0;
		LLUUID mat_id;
		bool mat_ready = false;
		S32 te_idx = face ? face->getTEOffset() : -1;
		if (face && face->getViewerObject())
		{
			obj_id = face->getViewerObject()->getID();
			pool = face->getPoolType();
			const LLTextureEntry* te = face->getTextureEntry();
			if (te)
			{
				mat_id = te->getGLTFMaterialId();
				LLGLTFMaterial* mat = te->getGLTFMaterial();
				mat_ready = mat && mat->mReady;
			}
		}
		static const LLUUID kPinkObjA("4f4029a8-6920-be11-a745-467924edbf68");
		static const LLUUID kPinkObjB("fc6fea2c-baa3-eddd-dcf8-2c7c389887ee");
		bool watch = obj_id == kPinkObjA || obj_id == kPinkObjB;
		if (watch && pink_obj_logs < 80)
		{
			++pink_obj_logs;
			LLUUID tex_id = params.mTexture.notNull() ? params.mTexture->getID() : LLUUID::null;
			LLUUID face_tex;
			if (face && face->getTexture())
			{
				face_tex = face->getTexture()->getID();
			}
			LL_WARNS("PinkObj") << "obj=" << obj_id
				<< " te=" << te_idx
				<< " pool=" << pool
				<< " idx=" << (S32)idx_face
				<< " channels=" << channels
				<< " missing=" << (missing ? 1 : 0)
				<< " mat=" << mat_id
				<< " ready=" << (mat_ready ? 1 : 0)
				<< " tex=" << tex_id
				<< " face_tex=" << face_tex
				<< LL_ENDL;
		}
		else if ((bad_idx || missing) && pink_tex_logs < 20)
		{
			++pink_tex_logs;
			LLUUID tex_id = params.mTexture.notNull() ? params.mTexture->getID() : LLUUID::null;
			LL_WARNS("PinkTex") << "idx_face=" << (S32)idx_face
				<< " channels=" << channels
				<< " indexed=" << (indexed ? 1 : 0)
				<< " bad_idx=" << (bad_idx ? 1 : 0)
				<< " missing=" << (missing ? 1 : 0)
				<< " list=" << (S32)params.mTextureList.size()
				<< " pool=" << pool
				<< " tex=" << tex_id
				<< " obj=" << obj_id
				<< " mat=" << mat_id
				<< " ready=" << (mat_ready ? 1 : 0)
				<< LL_ENDL;
		}
	}
	allynMarkTextureLoading(params);
	if (params.mVertexBuffer.notNull())
	{
		if (params.mGroup)
		{
			params.mGroup->rebuildMesh();
		}
		params.mVertexBuffer->setBuffer(mask);
		params.mVertexBuffer->drawRange(params.mDrawMode, params.mStart, params.mEnd, params.mCount, params.mOffset);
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
