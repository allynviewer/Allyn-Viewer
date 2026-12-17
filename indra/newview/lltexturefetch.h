/** 
 * @file lltexturefetch.h
 * @brief Object for managing texture fetches.
 *
 * $LicenseInfo:firstyear=2000&license=viewergpl$
 * 
 * Copyright (c) 2000-2009, Linden Research, Inc.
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
#ifndef LL_LLTEXTUREFETCH_H
#define LL_LLTEXTUREFETCH_H
#include <vector>
#include <map>
#include <set>
#include "lldir.h"
#include "llimage.h"
#include "lluuid.h"
#include "llworkerthread.h"
#include "lltextureinfo.h"
#include "llapr.h"
#include "llatomic.h"
#include "llstat.h"
#include "llviewertexture.h"
class LLViewerTexture;
class LLTextureFetchWorker;
class HTTPGetResponder;
class LLImageDecodeThread;
class LLHost;
class LLViewerAssetStats;
class LLTextureCache;
class LLTextureFetch : public LLWorkerThread
{
	friend class LLTextureFetchWorker;
	friend class HTTPGetResponder;
public:
	LLTextureFetch(LLTextureCache* cache, LLImageDecodeThread* imagedecodethread, bool threaded, bool qa_mode = false);
	~LLTextureFetch();
	class TFRequest;
	S32 update(F32 max_time_ms);
	void shutDownTextureCacheThread() ;
	void shutDownImageDecodeThread() ;
	bool createRequest(FTType f_type, const std::string& url, const LLUUID& id, const LLHost& host, F32 priority,
					   S32 w, S32 h, S32 c, S32 discard, bool needs_aux, bool can_use_http, F32 screen_px = 0.f,
					   bool first_show = false, bool urgent = false, bool interface_image = false, bool avatar_wear = false);
	void deleteRequest(const LLUUID& id, bool cancel);
	void deleteAllRequests();
	bool getRequestFinished(const LLUUID& id, S32& discard_level,
							LLPointer<LLImageRaw>& raw, LLPointer<LLImageRaw>& aux, S32& worker_state);
	bool getRequestCannotRefine(const LLUUID& id);
	bool updateRequestPriority(const LLUUID& id, F32 priority);
	void updateRequestScreen(const LLUUID& id, F32 screen_px, F32 priority_distance = -1.f);
	void markRequestUrgent(const LLUUID& id);
	bool receiveImageHeader(const LLHost& host, const LLUUID& id, U8 codec, U16 packets, U32 totalbytes, U16 data_size, U8* data);
	bool receiveImagePacket(const LLHost& host, const LLUUID& id, U16 packet_num, U16 data_size, U8* data);
	BOOL isFromLocalCache(const LLUUID& id);
	S32 getFetchState(const LLUUID& id, F32& decode_progress_p, F32& requested_priority_p,
					  U32& fetch_priority_p, F32& fetch_dtime_p, F32& request_dtime_p, bool& can_use_http);
	void dump();
	S32 getNumRequests();
	S32 getNumHTTPRequests();
	U32 getTotalNumHTTPRequests();
	void recordHttpResult(S32 status, bool is_map_tile, S32 received_bytes);
	U32 getHttpOkCount() const { return mHttpOkCount; }
	U32 getHttpPartialCount() const { return mHttpPartialCount; }
	U32 getHttpForbiddenCount() const { return mHttpForbiddenCount; }
	U32 getHttpNotFoundCount() const { return mHttpNotFoundCount; }
	U32 getHttpOtherFailCount() const { return mHttpOtherFailCount; }
	U32 getHttpMapFailCount() const { return mHttpMapFailCount; }
	U32 getHttpTextureBytes() const { return mHttpTextureBytes; }
	void noteViewerAccept() { mViewerAccept += 1; }
	void noteGpuReplace() { mGpuReplace += 1; }
	void noteGpuOk() { mGpuOk += 1; }
	void noteGpuFail() { mGpuFail += 1; }
	void noteGpuSkip() { mGpuSkip += 1; }
	U32 getDecodeStartedCount() const { return mDecodeStarted; }
	U32 getRefineDecodedCount() const { return mRefineDecoded; }
	U32 getSameLevelDecodeCount() const { return mSameLevelDecode; }
	void revokeDiscardedRaw(const LLUUID& id, S32 dropped_discard, S32 gpu_discard);
	void noteUploadedDiscard(const LLUUID& id, S32 discard);
	S32 getHttpSendWaiting() const { return (S32)mHttpSendWaiting; }
	S32 textureHttpWater() const;
	bool texturesNeedHttpRoom() const;
	bool deferFinerFetch() const;
    S32 getPending();
	void lockQueue() { mQueueMutex.lock(); }
	void unlockQueue() { mQueueMutex.unlock(); }
	LLTextureFetchWorker* getWorker(const LLUUID& id);
	LLTextureFetchWorker* getWorkerAfterLock(const LLUUID& id);
	void commandSetRegion(U64 region_handle);
	void commandSendMetrics(const std::string & caps_url,
							const LLUUID & session_id,
							const LLUUID & agent_id,
							LLViewerAssetStats * main_stats);
	void commandDataBreak();
	bool isQAMode() const				{ return mQAMode; }
	void updateStateStats(U32 cache_read, U32 cache_write);
	void getStateStats(U32 * cache_read, U32 * cache_write);
protected:
	void addToNetworkQueue(LLTextureFetchWorker* worker);
	void removeFromNetworkQueue(LLTextureFetchWorker* worker, bool cancel);
	void addToHTTPQueue(const LLUUID& id);
	void removeFromHTTPQueue(const LLUUID& id, S32 received_size = 0);
	void noteHttpWait(U32& posted, bool& active, U32 rank);
	void clearHttpWait(U32 posted, bool& active);
	void removeRequest(LLTextureFetchWorker* worker, bool cancel, bool bNeedsLock = true);
	bool runCondition();
private:
	void sendRequestListToSimulators();
	void startThread(void);
	void endThread(void);
	void threadedUpdate(void);
	void serviceWaits();
	void commonUpdate();
	void cmdEnqueue(TFRequest *);
	TFRequest * cmdDequeue();
	void cmdDoWork();
public:
	LLUUID mDebugID;
	S32 mDebugCount;
	BOOL mDebugPause;
	S32 mPacketCount;
	S32 mBadPacketCount;
private:
	LLMutex mQueueMutex;
	LLMutex mNetworkQueueMutex;
public:
	static LLStat sCacheHitRate;
	static LLStat sCacheReadLatency;
private:
	LLTextureCache* mTextureCache;
	LLImageDecodeThread* mImageDecodeThread;
	typedef std::map<LLUUID,LLTextureFetchWorker*> map_t;
	map_t mRequestMap;
	typedef uuid_set_t queue_t;
	queue_t mNetworkQueue;
	queue_t mHTTPTextureQueue;
	std::multiset<U32> mHttpWaitRanks;
	typedef std::map<LLHost,uuid_set_t > cancel_queue_t;
	cancel_queue_t mCancelQueue;
	LLTextureInfo mTextureInfo;
	U32 mTotalHTTPRequests ;
	typedef std::deque<TFRequest *> command_queue_t;
	command_queue_t mCommands;
	const bool mQAMode;
	U32 mTotalCacheReadCount;
	U32 mTotalCacheWriteCount;
	LLAtomicU32 mHttpOkCount;
	LLAtomicU32 mHttpPartialCount;
	LLAtomicU32 mHttpForbiddenCount;
	LLAtomicU32 mHttpNotFoundCount;
	LLAtomicU32 mHttpOtherFailCount;
	LLAtomicU32 mHttpMapFailCount;
	LLAtomicU32 mHttpTextureBytes;
	LLAtomicU32 mCacheServed;
	LLAtomicU32 mCachePartial;
	LLAtomicU32 mCacheMiss;
	LLAtomicU32 mCacheSkipped;
	LLAtomicU32 mCacheWriteOk;
	LLAtomicU32 mCacheWriteFail;
	S32 mDecodeSlots;
	LLAtomicS32 mDecodesInFlight;
	LLAtomicS32 mFirstShowWaiting;
	LLAtomicS32 mFirstCompleteWaiting;
	LLAtomicS32 mWearFirstWaiting;
	LLAtomicU32 mWearFirstCount;
	LLAtomicU32 mWearFirstMsSum;
	LLAtomicU32 mWearFirstBucket0;
	LLAtomicU32 mWearFirstBucket1;
	LLAtomicU32 mWearFirstBucket2;
	LLAtomicU32 mWearFirstBucket3;
	LLAtomicS32 mHttpSendWaiting;
	LLAtomicU32 mHttpBlockWorld;
	LLAtomicU32 mYieldMesh;
	LLAtomicU32 mYieldApprove;
	LLAtomicU32 mYieldDecode;
	LLAtomicU32 mDecodeStarted;
	LLAtomicU32 mBakeDecodeStarted;
	LLAtomicU32 mBakeMeshYield;
	LLAtomicU32 mWakeHttp;
	LLAtomicU32 mWakeDecode;
	LLAtomicU32 mWakeDecodeSelf;
	LLAtomicU32 mWakeDecodeWear;
	LLAtomicU32 mWakeDecodeWorld;
	LLAtomicU32 mFirstCompleteStarted;
	LLAtomicU32 mFirstCompleteDecoded;
	LLAtomicU32 mRefineStarted;
	LLAtomicU32 mRefineDecoded;
	LLAtomicU32 mRefineFull;
	LLAtomicU32 mRefineWhileFirst;
	LLAtomicU32 mRefineWhileComplete;
	LLAtomicU32 mRefineWearWhileWorldFirst;
	LLAtomicU32 mRefineYield;
	LLAtomicU32 mYieldSlot;
	LLAtomicU32 mYieldWait;
	LLAtomicU32 mYieldFull;
	LLAtomicU32 mYieldLow;
	LLAtomicU32 mYieldRank;
	LLAtomicU32 mRefineStarveSkip;
	LLAtomicU32 mStarvationPromote;
	LLAtomicU32 mSameLevelSkip;
	LLAtomicU32 mSameLevelDecode;
	LLAtomicU32 mViewerAccept;
	LLAtomicU32 mGpuReplace;
	LLAtomicU32 mGpuOk;
	LLAtomicU32 mGpuFail;
	LLAtomicU32 mGpuSkip;
public:
	static volatile bool svMetricsDataBreak;
};
#endif
