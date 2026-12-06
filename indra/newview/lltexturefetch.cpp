/**
 * @file lltexturefetch.cpp
 * @brief Object which fetches textures from the cache and/or network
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
#include <iostream>
#include <boost/regex.hpp>
#include <boost/lexical_cast.hpp>
#include "llstl.h"
#include "message.h"
#include "lltexturefetch.h"
#include "aicurl.h"
#include "lldir.h"
#include "llhttpclient.h"
#include "llhttpstatuscodes.h"
#include "llimage.h"
#include "llimagej2c.h"
#include "llimageworker.h"
#include "llassetfetchrank.h"
#include "llworkerthread.h"
#include "message.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "lltexturecache.h"
#include "llviewercontrol.h"
#include "llviewertexturelist.h"
#include "llviewertexture.h"
#include "llviewerregion.h"
#include "llviewerstats.h"
#include "llviewerstatsrecorder.h"
#include "llviewerassetstats.h"
#include "llworld.h"
#include "llsdutil.h"
#include "llstartup.h"
#include "llmeshrepository.h"
#include "llviewerobjectlist.h"
#include "llvovolume.h"
#include "llvolume.h"
#include "llsdserialize.h"
#include "llbuffer.h"
#include "llhttpretrypolicy.h"
#include "hippogridmanager.h"
const U32 FETCH_WAIT_PRIORITY = 1;
const F32 FETCH_UNPLACED_WAIT = 8.f;
const S32 TEXTURE_HTTP_HIGH_WATER = 24;
const S32 TEXTURE_HTTP_COLD_WATER = 48;
static U32 parkedFetchPriority(U32 rank)
{
	if (rank < FETCH_WAIT_PRIORITY)
	{
		rank = FETCH_WAIT_PRIORITY;
	}
	if (rank >= LLWorkerThread::PRIORITY_LOW)
	{
		rank = LLWorkerThread::PRIORITY_LOW - 1;
	}
	return rank;
}
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/classification.hpp>
class AIHTTPTimeoutPolicy;
extern AIHTTPTimeoutPolicy HTTPGetResponder_timeout;
extern AIHTTPTimeoutPolicy lcl_responder_timeout;
extern AIHTTPTimeoutPolicy assetReportHandler_timeout;
LLStat LLTextureFetch::sCacheHitRate("texture_cache_hits", 128);
LLStat LLTextureFetch::sCacheReadLatency("texture_cache_read_latency", 128);
static const char * const LOG_TXT = "Texture";
class LLTextureFetchWorker : public LLWorkerClass
{
	friend class LLTextureFetch;
	friend class HTTPGetResponder;
private:
	class CacheReadResponder : public LLTextureCache::ReadResponder
	{
	public:
		CacheReadResponder(LLTextureFetch* fetcher, const LLUUID& id, LLImageFormatted* image)
			: mFetcher(fetcher), mID(id)
		{
			setImage(image);
		}
		virtual void completed(bool success)
		{
			LLTextureFetchWorker* worker = mFetcher->getWorker(mID);
			if (worker)
			{
 				worker->callbackCacheRead(success, mFormattedImage, mImageSize, mImageLocal);
			}
		}
	private:
		LLTextureFetch* mFetcher;
		LLUUID mID;
	};
	class CacheWriteResponder : public LLTextureCache::WriteResponder
	{
	public:
		CacheWriteResponder(LLTextureFetch* fetcher, const LLUUID& id)
			: mFetcher(fetcher), mID(id)
		{
		}
		virtual void completed(bool success)
		{
			LLTextureFetchWorker* worker = mFetcher->getWorker(mID);
			if (worker)
			{
				worker->callbackCacheWrite(success);
			}
		}
	private:
		LLTextureFetch* mFetcher;
		LLUUID mID;
	};
	class DecodeResponder : public LLImageDecodeThread::Responder
	{
	public:
		DecodeResponder(LLTextureFetch* fetcher, const LLUUID& id, LLTextureFetchWorker* worker)
			: mFetcher(fetcher), mID(id), mWorker(worker)
		{
		}
		virtual void completed(bool success, LLImageRaw* raw, LLImageRaw* aux)
		{
			LLTextureFetchWorker* worker = mFetcher->getWorker(mID);
			if (worker)
			{
 				worker->callbackDecoded(success, raw, aux);
			}
		}
	private:
		LLTextureFetch* mFetcher;
		LLUUID mID;
		LLTextureFetchWorker* mWorker;
	};
	struct Compare
	{
		bool operator()(const LLTextureFetchWorker* lhs, const LLTextureFetchWorker* rhs) const
		{
			const F32 lpriority = lhs->mImagePriority;
			const F32 rpriority = rhs->mImagePriority;
			if (lpriority > rpriority)
				return true;
			else if (lpriority < rpriority)
				return false;
			else
				return lhs < rhs;
		}
	};
public:
	bool doWork(S32 param);
	void finishWork(S32 param, bool completed);
	bool deleteOK();
	~LLTextureFetchWorker();
	S32 callbackHttpGet(U32 offset, U32 length,
						 const LLChannelDescriptors& channels,
						 const LLHTTPClient::ResponderBase::buffer_ptr_t& buffer,
						 bool partial, bool success);
	void callbackCacheRead(bool success, LLImageFormatted* image,
						   S32 imagesize, BOOL islocal);
	void callbackCacheWrite(bool success);
	void callbackDecoded(bool success, LLImageRaw* raw, LLImageRaw* aux);
	void setGetStatus(U32 status, const std::string& reason)
	{
		LLMutexLock lock(&mWorkMutex);
		mGetStatus = status;
		mGetReason = reason;
	}
	void setCanUseHTTP(bool can_use_http) { mCanUseHTTP = can_use_http; }
	bool getCanUseHTTP() const { return mCanUseHTTP; }
	void classifyLoad(S32& kind, S32& stage) const
	{
		kind = 0;
		if (mFTType == FTT_SERVER_BAKE) kind = 1;
		else if (mFTType == FTT_HOST_BAKE) kind = 2;
		else if (mFTType == FTT_MAP_TILE) kind = 3;
		stage = 0;
		switch (mState)
		{
		case LOAD_FROM_TEXTURE_CACHE:
		case CACHE_POST:
			stage = 1;
			break;
		case SEND_HTTP_REQ:
			stage = 2;
			break;
		case WAIT_HTTP_REQ:
			stage = 3;
			break;
		case DECODE_IMAGE:
		case DECODE_IMAGE_UPDATE:
			stage = 4;
			break;
		case LOAD_FROM_SIMULATOR:
		case SEND_UDP_REQ:
		case WAIT_UDP_REQ:
			stage = 5;
			break;
		case WRITE_TO_CACHE:
		case WAIT_ON_WRITE:
			stage = 6;
			break;
		default:
			break;
		}
	}
	LLTextureFetch & getFetcher() { return *mFetcher; }
protected:
	LLTextureFetchWorker(LLTextureFetch* fetcher, FTType f_type,
						 const std::string& url, const LLUUID& id, const LLHost& host,
						 F32 priority, S32 discard, S32 size, F32 screen_px, bool first_show, bool urgent, bool interface_image, bool avatar_wear);
private:
	void startWork(S32 param);
	void endWork(S32 param, bool aborted);
	void resetFormattedData();
	void setImagePriority(F32 priority);
	void setDesiredDiscard(S32 discard, S32 size);
	bool insertPacket(S32 index, U8* data, S32 size);
	void clearPackets();
	void setupPacketData();
	U32 calcWorkPriority();
	void removeFromCache();
	bool processSimulatorPackets();
	bool writeToCacheComplete();
	void recordTextureStart(bool is_http);
	void recordTextureDone(bool is_http);
	void fitLoadedDiscard();
	U32 runnablePriority() const;
	void holdFirstWait();
	void releaseFirstWait();
	void holdFirstComplete();
	void releaseFirstComplete();
	void holdWearFirst();
	void releaseWearFirst();
	void enterDecode();
	void rankDecodeQueue();
	void beginDecode();
	void endDecode();
	void diagDecode(U32 bit, const char* event, S32 pedido, S32 efetivo, F32 seconds);
	enum
	{
		DIAG_FIRST = 1u,
		DIAG_BAKE = 2u,
		DIAG_COARSE = 4u,
		DIAG_REFINE = 8u,
		DIAG_WAIT = 16u,
		DIAG_PROMOTE = 32u,
		DIAG_FAIL = 64u,
		DIAG_FIRST_COMPLETE = 128u
	};
	void lockWorkMutex() { mWorkMutex.lock(); }
	void unlockWorkMutex() { mWorkMutex.unlock(); }
private:
	enum e_state
	{
		INVALID = 0,
		INIT,
		LOAD_FROM_TEXTURE_CACHE,
		CACHE_POST,
		LOAD_FROM_NETWORK,
		LOAD_FROM_SIMULATOR,
		SEND_UDP_REQ,
		WAIT_UDP_REQ,
		SEND_HTTP_REQ,
		WAIT_HTTP_REQ,
		DECODE_IMAGE,
		DECODE_IMAGE_UPDATE,
		WRITE_TO_CACHE,
		WAIT_ON_WRITE,
		DONE
	};
	enum e_request_state
	{
		UNSENT = 0,
		QUEUED = 1,
		SENT_SIM = 2
	};
	enum e_write_to_cache_state
	{
		NOT_WRITE = 0,
		CAN_WRITE = 1,
		SHOULD_WRITE = 2
	};
	static const char* sStateDescs[];
	e_state mState;
	void setState(e_state new_state);
	e_write_to_cache_state mWriteToCacheState;
	LLTextureFetch* mFetcher;
	LLPointer<LLImageFormatted> mFormattedImage;
	LLPointer<LLImageRaw>       mRawImage,
								mAuxImage;
	const FTType mFTType;
	LLUUID mID;
	LLHost mHost;
	std::string mUrl;
	AIPerServicePtr mPerServicePtr;
	U8 mType;
	F32 mImagePriority;
	F32 mScreenPixels;
	F32 mPriorityDistance;
	U32 mWorkPriority;
	F32 mRequestedPriority;
	S32                         mDesiredDiscard,
								mSimRequestedDiscard,
								mRequestedDiscard,
								mLoadedDiscard,
								mDecodedDiscard,
								mFinestDecoded;
	LLFrameTimer                mRequestedTimer,
								mFetchTimer;
	LLTimer			mCacheReadTimer;
	F32				mCacheReadTime;
	LLTextureCache::handle_t    mCacheReadHandle,
								mCacheWriteHandle;
	std::vector<U8> mHttpBuffer;
	S32                         mRequestedSize,
								mRequestedOffset,
								mDesiredSize,
								mFileSize,
								mCachedSize;
	e_request_state mSentRequest;
	handle_t mDecodeHandle;
	BOOL mLoaded;
	BOOL mDecoded;
	bool mRevokeAwaitGpu;
	BOOL mWritten;
	BOOL mNeedsAux;
	bool mNeedsFirstShow;
	bool mUrgent;
	bool mAvatarWear;
	bool mInterface;
	bool mCannotRefine;
	boost::atomic<bool> mDecodeActive;
	boost::atomic<bool> mWaitingFirst;
	boost::atomic<bool> mWaitingFirstComplete;
	boost::atomic<bool> mWaitingWear;
	U32 mDiagBits;
	S32 mDiagCompleteDiscard;
	S32 mDiagCacheDiscard;
	LLTimer mDiagDecodeTimer;
	bool mHttpWaiting;
	U32 mHttpWaitRank;
	BOOL mHaveAllData;
	BOOL mInLocalCache;
	bool                        mCanUseHTTP,
								mCanUseNET ;
	S32 mHTTPFailCount;
	S32 mRetryAttempt;
	S32 mActiveCount;
	U32 mGetStatus;
	std::string mGetReason;
	LLMutex mWorkMutex;
	struct PacketData
	{
		PacketData(U8* data, S32 size)
		:	mData(data), mSize(size)
		{}
		~PacketData() { clearData(); }
		void clearData() { delete[] mData; mData = NULL; }
		U8* mData;
		U32 mSize;
	};
	std::vector<PacketData*> mPackets;
	S32 mFirstPacket;
	S32 mLastPacket;
	U16 mTotalPackets;
	U8 mImageCodec;
	LLViewerAssetStats::duration_t mMetricsStartTime;
	U32						mHttpReplySize,
							mHttpReplyOffset;
	U32						mCacheReadCount,
							mCacheWriteCount;
};
class HTTPGetResponder : public LLHTTPClient::ResponderWithCompleted
{
	LOG_CLASS(HTTPGetResponder);
public:
	HTTPGetResponder( FTType f_type, LLTextureFetch* fetcher, const LLUUID& id, U64 startTime, S32 requestedSize, U32 offset)
		: mFetcher(fetcher)
		, mID(id)
		, mMetricsStartTime(startTime)
		, mRequestedSize(requestedSize)
		, mRequestedOffset(offset)
		, mReplyOffset(0)
		, mReplyLength(0)
		, mReplyFullLength(0)
		, mFTType(f_type)
	{
		mFetchRetryPolicy = new LLAdaptiveRetryPolicy(10.0,3600.0,2.0,10);
	}
	~HTTPGetResponder()
	{
	}
	bool needsHeaders(void) const { return true; }
	void completedHeaders(void) {
		LL_DEBUGS("Texture") << "HTTP HEADERS COMPLETE: " << mID << LL_ENDL;
		std::string	rangehdr;
		if (mReceivedHeaders.getFirstValue("content-range", rangehdr))
		{
			std::vector<std::string> tokens;
			boost::split(tokens,rangehdr,boost::is_any_of(" -/"));
			if(tokens.size() == 4 && !stricmp(tokens[0].c_str(),"bytes"))
			{
				U32 first(0), last(0), len(0);
				try
				{
					first = boost::lexical_cast<U32>(tokens[1].c_str());
					last = boost::lexical_cast<U32>(tokens[2].c_str());
				}
				catch( boost::bad_lexical_cast& )
				{
					return;
				}
				if(tokens[3] != "*")
				{
					try
					{
						len = boost::lexical_cast<U32>(tokens[3].c_str());
					}
					catch( boost::bad_lexical_cast& )
					{
						len = 0;
					}
				}
				if(first <= last && (!len || last < len))
				{
					mReplyOffset = first;
					mReplyLength = last - first + 1;
					mReplyFullLength = len;
					LL_DEBUGS("Texture") << " mReplyOffset=" << mReplyOffset << " mReplyLength=" << mReplyLength << " mReplyFullLength=" << mReplyFullLength << LL_ENDL;
				}
			}
		}
	}
	void completedRaw(LLChannelDescriptors const& channels,
								  buffer_ptr_t const& buffer)
	{
		static LLCachedControl<bool> log_to_viewer_log(gSavedSettings,"LogTextureDownloadsToViewerLog");
		static LLCachedControl<bool> log_to_sim(gSavedSettings,"LogTextureDownloadsToSimulator");
		static LLCachedControl<bool> log_texture_traffic(gSavedSettings,"LogTextureNetworkTraffic") ;
		if (log_to_viewer_log || log_to_sim)
		{
			mFetcher->mTextureInfo.setRequestStartTime(mID, mMetricsStartTime);
			mFetcher->mTextureInfo.setRequestType(mID, LLTextureInfoDetails::REQUEST_TYPE_HTTP);
			mFetcher->mTextureInfo.setRequestSize(mID, mRequestedSize);
			mFetcher->mTextureInfo.setRequestOffset(mID, mRequestedOffset);
			mFetcher->mTextureInfo.setRequestCompleteTimeAndLog(mID, LLTimer::getTotalTime());
		}
		LL_DEBUGS("Texture") << "HTTP COMPLETE: " << mID << LL_ENDL;
		if (mFetcher)
		{
			mFetcher->recordHttpResult(mStatus, mFTType == FTT_MAP_TILE, (S32)mReplyLength);
		}
		LLTextureFetchWorker* worker = mFetcher->getWorker(mID);
		if (worker)
		{
			worker->lockWorkMutex();
			bool success = false;
			bool partial = false;
			if (HTTP_OK <= mStatus &&  mStatus < HTTP_MULTIPLE_CHOICES)
			{
				mFetchRetryPolicy->onSuccess();
				success = true;
				if (HTTP_PARTIAL_CONTENT == mStatus)
				{
					partial = true;
				}
			}
			if (!success)
			{
				if(mFTType == FTT_SERVER_BAKE)
				{
					mFetchRetryPolicy->onFailure(getStatus(), getResponseHeaders());
					F32 retry_after;
					if (mFetchRetryPolicy->shouldRetry(retry_after))
					{
						LL_INFOS(LOG_TXT) << mID << " will retry after " << retry_after << " seconds, resetting state to LOAD_FROM_NETWORK" << LL_ENDL;
						mFetcher->removeFromHTTPQueue(mID, 0);
						worker->setGetStatus(mStatus, mReason);
						worker->setState(LLTextureFetchWorker::LOAD_FROM_NETWORK);
						worker->unlockWorkMutex();
						return;
					}
				}
				worker->setGetStatus(mStatus, mReason);
				if (mFTType != FTT_MAP_TILE && !is_internal_http_error(mStatus))
				{
					LL_WARNS(LOG_TXT) << "CURL GET FAILED, status:" << mStatus
									  << " reason: " << mReason << LL_ENDL;
				}
			}
			S32BytesImplicit data_size = worker->callbackHttpGet(mReplyOffset, mReplyLength, channels, buffer, partial, success);
			if(log_texture_traffic && data_size > 0)
			{
				std::vector<LLViewerTexture*> textures;
				LLViewerTextureManager::findTextures(mID, textures);
				std::vector<LLViewerTexture*>::iterator iter = textures.begin();
				while (iter != textures.end())
				{
					LLViewerTexture* tex = *iter++;
					if (tex)
					{
						gTotalTextureBytesPerBoostLevel[tex->getBoostLevel()] += data_size;
					}
				}
			}
			mFetcher->removeFromHTTPQueue(mID, data_size);
			worker->recordTextureDone(true);
			worker->unlockWorkMutex();
		}
		else
		{
			mFetcher->removeFromHTTPQueue(mID);
 			LL_WARNS() << "Worker not found: " << mID << LL_ENDL;
		}
	}
	AICapabilityType capability_type(void) const { return cap_texture; }
	AIHTTPTimeoutPolicy const& getHTTPTimeoutPolicy(void) const { return HTTPGetResponder_timeout; }
	char const* getName(void) const { return "HTTPGetResponder"; }
private:
	LLTextureFetch* mFetcher;
	LLUUID mID;
	const FTType mFTType;
	LLPointer<LLHTTPRetryPolicy> mFetchRetryPolicy;
	U64 mMetricsStartTime;
	S32 mRequestedSize;
	U32 mRequestedOffset;
	U32 mReplyOffset;
	U32 mReplyLength;
	U32 mReplyFullLength;
};
class SGHostBlackList{
	static const int MAX_ERRORCOUNT = 20;
	struct BlackListEntry {
		std::string host;
		U64 timeUntil;
		U32 reason;
		int errorCount;
	};
	typedef std::vector<BlackListEntry> blacklist_t;
	typedef blacklist_t::iterator iter;
	static blacklist_t blacklist;
	static bool is_obsolete(BlackListEntry entry) {
			U64 now = LLTimer::getTotalTime();
			return (now > entry.timeUntil);
	}
	static void cleanup() {
		(void)std::remove_if(blacklist.begin(), blacklist.end(), is_obsolete);
	}
	static iter find(std::string host) {
		cleanup();
		for(blacklist_t::iterator i = blacklist.begin(); i != blacklist.end(); ++i) {
			if (i->host.find(host) == 0) return i;
		}
		return blacklist.end();
	}
public:
	static bool isBlacklisted(std::string url) {
		iter found = find(url);
		bool r = (found != blacklist.end()) && (found->errorCount > MAX_ERRORCOUNT);
		return r;
	}
	static void add(std::string url, float timeout, U32 reason) {
		LL_WARNS() << "Requested adding to blacklist: " << url << LL_ENDL;
		BlackListEntry entry;
		entry.host = url.substr(0, url.rfind("/"));
		if (entry.host.empty()) return;
		entry.timeUntil = LLTimer::getTotalTime() + timeout*1000;
		entry.reason = reason;
		entry.errorCount = 0;
		iter found = find(entry.host);
		if(found != blacklist.end()) {
			entry.errorCount = found->errorCount + 1;
			*found = entry;
			if (entry.errorCount > MAX_ERRORCOUNT) {
				std::string s;
				microsecondsToTimecodeString(entry.timeUntil, s);
				LL_WARNS() << "Blacklisting address " << entry.host
					<< "is blacklisted for " << timeout
					<< " seconds because of error " << reason
					<< LL_ENDL;
			}
		}
		else blacklist.push_back(entry);
	}
};
SGHostBlackList::blacklist_t SGHostBlackList::blacklist;
class LLTextureFetch::TFRequest
{
public:
	virtual ~TFRequest()
		{}
	virtual bool doWork(LLTextureFetch * fetcher) = 0;
};
namespace
{
class TFReqSetRegion : public LLTextureFetch::TFRequest
{
public:
	TFReqSetRegion(U64 region_handle)
		: LLTextureFetch::TFRequest(),
		  mRegionHandle(region_handle)
		{}
	TFReqSetRegion & operator=(const TFReqSetRegion &);
	virtual ~TFReqSetRegion()
		{}
	virtual bool doWork(LLTextureFetch * fetcher);
public:
	const U64 mRegionHandle;
};
class TFReqSendMetrics : public LLTextureFetch::TFRequest
{
public:
	TFReqSendMetrics(const std::string & caps_url,
					 const LLUUID & session_id,
					 const LLUUID & agent_id,
					 LLViewerAssetStats * main_stats)
		: LLTextureFetch::TFRequest(),
		  mCapsURL(caps_url),
		  mSessionID(session_id),
		  mAgentID(agent_id),
		  mMainStats(main_stats)
		{}
	TFReqSendMetrics & operator=(const TFReqSendMetrics &);
	virtual ~TFReqSendMetrics();
	virtual bool doWork(LLTextureFetch * fetcher);
public:
	const std::string mCapsURL;
	const LLUUID mSessionID;
	const LLUUID mAgentID;
	LLViewerAssetStats * mMainStats;
};
bool truncate_viewer_metrics(int max_regions, LLSD & metrics);
const S32 TEXTURE_INITIAL_BYTES = 16 * 1024;
const S32 TEXTURE_TYPICAL_EXTENT = 1024;
S32 discardForPixels(F32 full, F32 px)
{
	return LLImageJ2C::discardLevelForExtent((S32)full, px);
}
S32 firstRequestDiscard(F32 px)
{
	if (px <= 0.f)
	{
		return MAX_DISCARD_LEVEL;
	}
	S32 discard = discardForPixels((F32)TEXTURE_TYPICAL_EXTENT, px);
	if (discard < 1)
	{
		discard = 1;
	}
	return discard;
}
S32 firstRequestBytes(F32 px)
{
	if (px <= 0.f)
	{
		return TEXTURE_INITIAL_BYTES;
	}
	S32 bytes = LLImageJ2C::calcDataSizeJ2C(TEXTURE_TYPICAL_EXTENT, TEXTURE_TYPICAL_EXTENT, 3, firstRequestDiscard(px));
	if (bytes < TEXTURE_INITIAL_BYTES)
	{
		bytes = TEXTURE_INITIAL_BYTES;
	}
	return bytes;
}
S32 clampDiscard(S32 discard)
{
	if (discard < 0)
	{
		return 0;
	}
	if (discard > MAX_DISCARD_LEVEL)
	{
		return MAX_DISCARD_LEVEL;
	}
	return discard;
}
S32 discardForDecode(bool have_all, bool j2c, S32 loaded, S32 desired)
{
	S32 discard = loaded;
	if (j2c)
	{
		if (have_all)
		{
			discard = clampDiscard(desired);
		}
		else if (desired > discard)
		{
			discard = desired;
		}
	}
	else if (have_all)
	{
		discard = 0;
	}
	return discard;
}
const F32 TEXTURE_WORLD_FIRST_EXTENT = 64.f;
const F32 TEXTURE_WEAR_FIRST_EXTENT = 128.f;
F32 firstDecodeExtent(bool wear)
{
	return wear ? TEXTURE_WEAR_FIRST_EXTENT : TEXTURE_WORLD_FIRST_EXTENT;
}
S32 coarseDiscard(S32 full_w, S32 full_h, S32 discard, F32 extent)
{
	S32 full = full_w;
	if (full_h > full)
	{
		full = full_h;
	}
	if (full <= 0)
	{
		return clampDiscard(discard);
	}
	S32 coarse = LLImageJ2C::discardLevelForExtent(full, extent);
	if (coarse > discard)
	{
		discard = coarse;
	}
	return clampDiscard(discard);
}
enum DecodeStage
{
	DECODE_STAGE_NONE = 0,
	DECODE_STAGE_FIRST,
	DECODE_STAGE_FIRST_COMPLETE,
	DECODE_STAGE_REFINE
};
DecodeStage classifyDecodeStage(bool unseen, bool have_all, S32 discard, S32 finest)
{
	if (unseen)
	{
		return DECODE_STAGE_FIRST;
	}
	if (finest >= 0 && discard < finest)
	{
		if (!have_all)
		{
			return DECODE_STAGE_FIRST_COMPLETE;
		}
		return DECODE_STAGE_REFINE;
	}
	return DECODE_STAGE_NONE;
}
const U32 REFINE_STARVE_PROMOTE_AFTER = 32u;
}
const char* LLTextureFetchWorker::sStateDescs[] = {
	"INVALID",
	"INIT",
	"LOAD_FROM_TEXTURE_CACHE",
	"CACHE_POST",
	"LOAD_FROM_NETWORK",
	"LOAD_FROM_SIMULATOR",
	"SEND_UDP_REQ",
	"WAIT_UDP_REQ",
	"SEND_HTTP_REQ",
	"WAIT_HTTP_REQ",
	"DECODE_IMAGE",
	"DECODE_IMAGE_UPDATE",
	"WRITE_TO_CACHE",
	"WAIT_ON_WRITE",
	"DONE"
};
volatile bool LLTextureFetch::svMetricsDataBreak(true);
LLTextureFetchWorker::LLTextureFetchWorker(LLTextureFetch* fetcher,
										   FTType f_type,
										   const std::string& url,
										   const LLUUID& id,
										   const LLHost& host,
										   F32 priority,
										   S32 discard,
										   S32 size,
										   F32 screen_px,
										   bool first_show,
										   bool urgent,
										   bool interface_image,
										   bool avatar_wear)
	: LLWorkerClass(fetcher, "TextureFetch"),
	  mState(INIT),
	  mWriteToCacheState(NOT_WRITE),
	  mFetcher(fetcher),
	  mFTType(f_type),
	  mID(id),
	  mHost(host),
	  mUrl(url),
	  mImagePriority(priority),
	  mScreenPixels(screen_px),
	  mPriorityDistance(-1.f),
	  mWorkPriority(0),
	  mRequestedPriority(0.f),
	  mDesiredDiscard(-1),
	  mSimRequestedDiscard(-1),
	  mRequestedDiscard(-1),
	  mLoadedDiscard(-1),
	  mDecodedDiscard(-1),
	  mFinestDecoded(-1),
	  mCacheReadTime(0.f),
	  mCacheReadHandle(LLTextureCache::nullHandle()),
	  mCacheWriteHandle(LLTextureCache::nullHandle()),
	  mRequestedSize(0),
	  mRequestedOffset(0),
	  mDesiredSize(TEXTURE_CACHE_ENTRY_SIZE),
	  mFileSize(0),
	  mCachedSize(0),
	  mLoaded(FALSE),
	  mSentRequest(UNSENT),
	  mDecodeHandle(0),
	  mDecoded(FALSE),
	  mWritten(FALSE),
	  mNeedsAux(FALSE),
	  mNeedsFirstShow(first_show),
	  mUrgent(urgent),
	  mAvatarWear(avatar_wear),
	  mInterface(interface_image),
	  mCannotRefine(false),
	  mDecodeActive(false),
	  mWaitingFirst(false),
	  mWaitingFirstComplete(false),
	  mWaitingWear(false),
	  mDiagBits(0),
	  mDiagCompleteDiscard(-2),
	  mDiagCacheDiscard(-2),
	  mHttpWaiting(false),
	  mHttpWaitRank(0),
	  mHaveAllData(FALSE),
	  mInLocalCache(FALSE),
	  mCanUseHTTP(true),
	  mHTTPFailCount(0),
	  mRetryAttempt(0),
	  mActiveCount(0),
	  mGetStatus(0),
	  mFirstPacket(0),
	  mLastPacket(-1),
	  mTotalPackets(0),
	  mImageCodec(IMG_CODEC_INVALID),
	  mMetricsStartTime(0),
	  mHttpReplySize(0U),
	  mHttpReplyOffset(0U),
	  mCacheReadCount(0U),
	  mCacheWriteCount(0U)
{
	mCanUseNET = mUrl.empty();
	if (!mCanUseNET)
	{
	  std::string servicename = AIPerService::extract_canonical_servicename(mUrl);
	  if (!servicename.empty())
	  {
		mPerServicePtr = AIPerService::instance(servicename);
	  }
	}
	calcWorkPriority();
	mType = host.isOk() ? LLImageBase::TYPE_AVATAR_BAKE : LLImageBase::TYPE_NORMAL;
	if (!mFetcher->mDebugPause)
	{
		addWork(0, runnablePriority());
	}
	setDesiredDiscard(discard, size);
}
void LLTextureFetchWorker::holdFirstWait()
{
	bool expected = false;
	if (mWaitingFirst.compare_exchange_strong(expected, true))
	{
		mFetcher->mFirstShowWaiting += 1;
	}
}
void LLTextureFetchWorker::holdWearFirst()
{
	bool expected = false;
	if (mWaitingWear.compare_exchange_strong(expected, true))
	{
		mFetcher->mWearFirstWaiting += 1;
	}
}
void LLTextureFetchWorker::holdFirstComplete()
{
	bool expected = false;
	if (mWaitingFirstComplete.compare_exchange_strong(expected, true))
	{
		mFetcher->mFirstCompleteWaiting += 1;
	}
}
void LLTextureFetchWorker::enterDecode()
{
	if (mFinestDecoded < 0 || mUrgent || mInterface)
	{
		holdFirstWait();
	}
	if (mFinestDecoded >= 0 && !mHaveAllData)
	{
		holdFirstComplete();
	}
	if (mAvatarWear && (mFinestDecoded < 0 || !mHaveAllData))
	{
		holdWearFirst();
	}
	setState(DECODE_IMAGE);
}
void LLTextureFetchWorker::rankDecodeQueue()
{
	bool first_image = mFinestDecoded < 0;
	bool zoom = mPriorityDistance >= 0.f && mPriorityDistance < 0.05f;
	bool near_wear = mAvatarWear && mPriorityDistance >= 0.f && mPriorityDistance < 16.f;
	bool cut = mInterface || (mUrgent && first_image) || ((zoom || near_wear) && first_image);
	S32 slots = mFetcher->mDecodeSlots;
	if (slots < 1)
	{
		slots = 1;
	}
	bool backlog = (S32)mFetcher->mFirstShowWaiting > slots
		|| (S32)mFetcher->mFirstCompleteWaiting > slots;
	if (backlog && !cut)
	{
		setPriority(parkedFetchPriority(mWorkPriority));
	}
	else
	{
		setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
	}
}
void LLTextureFetchWorker::releaseWearFirst()
{
	bool expected = true;
	if (mWaitingWear.compare_exchange_strong(expected, false))
	{
		if ((S32)mFetcher->mWearFirstWaiting > 0)
		{
			mFetcher->mWearFirstWaiting -= 1;
		}
	}
}
void LLTextureFetchWorker::releaseFirstComplete()
{
	bool expected = true;
	if (mWaitingFirstComplete.compare_exchange_strong(expected, false))
	{
		if ((S32)mFetcher->mFirstCompleteWaiting > 0)
		{
			mFetcher->mFirstCompleteWaiting -= 1;
		}
	}
}
void LLTextureFetchWorker::releaseFirstWait()
{
	bool expected = true;
	if (mWaitingFirst.compare_exchange_strong(expected, false))
	{
		if ((S32)mFetcher->mFirstShowWaiting > 0)
		{
			mFetcher->mFirstShowWaiting -= 1;
		}
	}
	releaseWearFirst();
}
void LLTextureFetchWorker::diagDecode(U32 bit, const char* event, S32 pedido, S32 efetivo, F32 seconds)
{
	if (bit != 0 && (mDiagBits & bit) != 0)
	{
		return;
	}
	if (bit != 0)
	{
		mDiagBits |= bit;
	}
	LL_INFOS("AllynDecode") << event
		<< " id=" << mID
		<< " tipo=" << (S32)mFTType
		<< " finest=" << mFinestDecoded
		<< " desired=" << mDesiredDiscard
		<< " pedido=" << pedido
		<< " efetivo=" << efetivo
		<< " voo=" << (S32)mFetcher->mDecodesInFlight
		<< " espera=" << (S32)mFetcher->mFirstShowWaiting
		<< " espera_completo=" << (S32)mFetcher->mFirstCompleteWaiting
		<< " ms=" << (S32)(seconds * 1000.f)
		<< LL_ENDL;
}
void LLTextureFetchWorker::beginDecode()
{
	bool expected = false;
	if (mDecodeActive.compare_exchange_strong(expected, true))
	{
		mFetcher->mDecodesInFlight += 1;
	}
}
void LLTextureFetchWorker::endDecode()
{
	bool expected = true;
	if (mDecodeActive.compare_exchange_strong(expected, false))
	{
		if ((S32)mFetcher->mDecodesInFlight > 0)
		{
			mFetcher->mDecodesInFlight -= 1;
		}
	}
}
LLTextureFetchWorker::~LLTextureFetchWorker()
{
	endDecode();
	releaseFirstWait();
	releaseFirstComplete();
	if (mFetcher)
	{
		mFetcher->clearHttpWait(mHttpWaitRank, mHttpWaiting);
	}
	llassert_always(!haveWork());
	lockWorkMutex();
	if (mCacheReadHandle != LLTextureCache::nullHandle() && mFetcher->mTextureCache)
	{
		mFetcher->mTextureCache->readComplete(mCacheReadHandle, true);
	}
	if (mCacheWriteHandle != LLTextureCache::nullHandle() && mFetcher->mTextureCache)
	{
		mFetcher->mTextureCache->writeComplete(mCacheWriteHandle, true);
	}
	mFormattedImage = NULL;
	clearPackets();
	unlockWorkMutex();
	mFetcher->removeFromHTTPQueue(mID);
	mFetcher->updateStateStats(mCacheReadCount, mCacheWriteCount);
}
void LLTextureFetchWorker::clearPackets()
{
	for_each(mPackets.begin(), mPackets.end(), DeletePointer());
	mPackets.clear();
	mTotalPackets = 0;
	mLastPacket = -1;
	mFirstPacket = 0;
}
void LLTextureFetchWorker::setupPacketData()
{
	S32 data_size = 0;
	if (mFormattedImage.notNull())
	{
		data_size = mFormattedImage->getDataSize();
	}
	if (data_size > 0)
	{
		mFirstPacket = (data_size - FIRST_PACKET_SIZE) / MAX_IMG_PACKET_SIZE + 1;
		if (FIRST_PACKET_SIZE + (mFirstPacket-1) * MAX_IMG_PACKET_SIZE != data_size)
		{
			LL_WARNS(LOG_TXT) << "Bad CACHED TEXTURE size: " << data_size << " removing." << LL_ENDL;
			removeFromCache();
			resetFormattedData();
			clearPackets();
		}
		else if (mFileSize > 0)
		{
			mLastPacket = mFirstPacket-1;
			mTotalPackets = (mFileSize - FIRST_PACKET_SIZE + MAX_IMG_PACKET_SIZE-1) / MAX_IMG_PACKET_SIZE + 1;
		}
		else
		{
			resetFormattedData();
			clearPackets();
		}
	}
}
U32 LLTextureFetchWorker::runnablePriority() const
{
	U32 band = mInterface ? (U32)LLWorkerThread::PRIORITY_URGENT : (U32)LLWorkerThread::PRIORITY_HIGH;
	return band | mWorkPriority;
}
U32 LLTextureFetchWorker::calcWorkPriority()
{
	static const F32 PRIORITY_SCALE = (F32)LLWorkerThread::PRIORITY_LOWBITS / LLViewerFetchedTexture::maxDecodePriority();
	mWorkPriority = llmin((U32)LLWorkerThread::PRIORITY_LOWBITS, (U32)(mImagePriority * PRIORITY_SCALE));
	return mWorkPriority;
}
void LLTextureFetchWorker::setDesiredDiscard(S32 discard, S32 size)
{
	bool prioritize = false;
	if (mDesiredDiscard != discard)
	{
		if (!haveWork())
		{
			calcWorkPriority();
			if (!mFetcher->mDebugPause)
			{
				addWork(0, runnablePriority());
			}
		}
		else if (mDesiredDiscard < discard)
		{
			prioritize = true;
		}
		mDesiredDiscard = discard;
		mDesiredSize = size;
	}
	else if (size > mDesiredSize)
	{
		mDesiredSize = size;
		prioritize = true;
	}
	mDesiredSize = llmax(mDesiredSize, TEXTURE_CACHE_ENTRY_SIZE);
	if ((prioritize && mState == INIT) || mState == DONE)
	{
		setState(INIT);
		setPriority(runnablePriority());
	}
}
void LLTextureFetchWorker::setImagePriority(F32 priority)
{
	F32 delta = fabs(priority - mImagePriority);
	U32 band = getPriority() & LLWorkerThread::PRIORITY_HIGHBITS;
	bool raise = mInterface && band < LLWorkerThread::PRIORITY_URGENT && band >= LLWorkerThread::PRIORITY_HIGH;
	bool retry = mInterface && band < LLWorkerThread::PRIORITY_HIGH
		&& (mState == DECODE_IMAGE || mState == SEND_HTTP_REQ);
	if (delta > (mImagePriority * .05f) || mState == DONE || raise || retry)
	{
		mImagePriority = priority;
		calcWorkPriority();
		if (mInterface && (raise || retry || band == LLWorkerThread::PRIORITY_HIGH))
		{
			band = LLWorkerThread::PRIORITY_URGENT;
		}
		setPriority(mWorkPriority | band);
	}
}
void LLTextureFetchWorker::resetFormattedData()
{
	std::vector<U8>().swap(mHttpBuffer);
	if (mFormattedImage.notNull())
	{
		mFormattedImage->deleteData();
	}
	mHttpReplySize = 0;
	mHttpReplyOffset = 0;
	mHaveAllData = FALSE;
}
void LLTextureFetchWorker::startWork(S32 param)
{
	llassert(mFormattedImage.isNull());
}
#include "llviewertexturelist.h"
bool LLTextureFetchWorker::doWork(S32 param)
{
	LLMutexLock lock(&mWorkMutex);
	if ((mFetcher->isQuitting() || getFlags(LLWorkerClass::WCF_DELETE_REQUESTED)))
	{
		if (mState < DECODE_IMAGE)
	{
			return true;
		}
	}
	if(mImagePriority < F_ALMOST_ZERO)
	{
		if (mState == INIT || mState == LOAD_FROM_NETWORK)
		{
			LL_DEBUGS(LOG_TXT) << mID << " abort: mImagePriority < F_ALMOST_ZERO" << LL_ENDL;
			return true;
		}
	}
	if(mState > CACHE_POST && !mCanUseNET && !mCanUseHTTP)
	{
		LL_WARNS(LOG_TXT) << mID << " abort, nowhere to get data" << LL_ENDL;
		return true ;
	}
	if (mFetcher->mDebugPause)
	{
		return false;
	}
	if (mID == mFetcher->mDebugID)
	{
		mFetcher->mDebugCount++;
	}
	if (mState != DONE)
	{
		mFetchTimer.reset();
	}
	if (mState == INIT)
	{
		if(gAssetStorage && std::find(gAssetStorage->mBlackListedAsset.begin(),
			gAssetStorage->mBlackListedAsset.end(),mID) != gAssetStorage->mBlackListedAsset.end())
		{
			LL_INFOS() << "Blacklisted asset " << mID.asString() << " was trying to be accessed!!!!!!" << LL_ENDL;
			setState(DONE);
			return true;
		}
		mRawImage = NULL ;
		mRequestedDiscard = -1;
		mLoadedDiscard = -1;
		mDecodedDiscard = -1;
		mRequestedSize = 0;
		mRequestedOffset = 0;
		mFileSize = 0;
		mCachedSize = 0;
		mLoaded = FALSE;
		mSentRequest = UNSENT;
		mDecoded  = FALSE;
		mWritten  = FALSE;
		std::vector<U8>().swap(mHttpBuffer);
		mHttpReplySize = 0;
		mHttpReplyOffset = 0;
		bool complete = mHaveAllData && mFormattedImage.notNull() && mFormattedImage->getDataSize() > 0;
		if (!complete)
		{
			mHaveAllData = FALSE;
		}
		clearPackets();
		mCacheReadHandle = LLTextureCache::nullHandle();
		mCacheWriteHandle = LLTextureCache::nullHandle();
		setState(LOAD_FROM_TEXTURE_CACHE);
		mDesiredSize = llmax(mDesiredSize, TEXTURE_CACHE_ENTRY_SIZE);
		LL_DEBUGS(LOG_TXT) << mID << ": Priority: " << llformat("%8.0f",mImagePriority)
							 << " Desired Discard: " << mDesiredDiscard << " Desired Size: " << mDesiredSize << LL_ENDL;
	}
	if (mState == LOAD_FROM_TEXTURE_CACHE)
	{
		if (mCacheReadHandle == LLTextureCache::nullHandle())
		{
			if (mHaveAllData && mFormattedImage.notNull() && mFormattedImage->getDataSize() > 0)
			{
				setState(CACHE_POST);
				return false;
			}
			U32 cache_priority = mInterface
				? (LLWorkerThread::PRIORITY_URGENT | LLWorkerThread::PRIORITY_LOWBITS)
				: mWorkPriority;
			S32 offset = mFormattedImage.notNull() ? mFormattedImage->getDataSize() : 0;
			S32 size = mDesiredSize - offset;
			if (size <= 0)
			{
				setState(CACHE_POST);
				return false;
			}
			mFileSize = 0;
			mLoaded = FALSE;
			if (mUrl.compare(0, 7, "file://") == 0)
			{
				setPriority(mInterface ? runnablePriority() : (LLWorkerThread::PRIORITY_LOW | mWorkPriority));
				++mCacheReadCount;
				std::string filename = mUrl.substr(7, std::string::npos);
				CacheReadResponder* responder = new CacheReadResponder(mFetcher, mID, mFormattedImage);
				mCacheReadHandle = mFetcher->mTextureCache->readFromCache(filename, mID, cache_priority,
																		  offset, size, responder);
				mCacheReadTimer.reset();
			}
			else if ((mUrl.empty() || mFTType==FTT_SERVER_BAKE))
			{
				setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
				++mCacheReadCount;
				CacheReadResponder* responder = new CacheReadResponder(mFetcher, mID, mFormattedImage);
				mCacheReadHandle = mFetcher->mTextureCache->readFromCache(mID, cache_priority,
																		  offset, size, responder);
				mCacheReadTimer.reset();
			}
			else if(!mUrl.empty() && mCanUseHTTP)
			{
				if (!(mUrl.compare(0, 7, "http://") == 0))
				{
					LL_WARNS() << "Unknown URL Type: " << mUrl << LL_ENDL;
				}
				mFetcher->mCacheSkipped += 1;
				U32 skipped = (U32)mFetcher->mCacheSkipped;
				if (skipped <= 20 || (skipped % 50) == 0)
				{
					LL_INFOS("AllynLoad") << "cache pulou " << mID << " tipo=" << (S32)mFTType << " #" << skipped << LL_ENDL;
				}
				setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
				setState(SEND_HTTP_REQ);
			}
			else
			{
				setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
				setState(LOAD_FROM_NETWORK);
			}
		}
		if (mLoaded)
		{
			if (mFetcher->mTextureCache->readComplete(mCacheReadHandle, false))
			{
				mCacheReadHandle = LLTextureCache::nullHandle();
				setState(CACHE_POST);
			}
			else
			{
				LL_DEBUGS(LOG_TXT) << mID << " this should never happen" << LL_ENDL;
				setPriority(FETCH_WAIT_PRIORITY);
				return false;
			}
		}
		else
		{
			setPriority(FETCH_WAIT_PRIORITY);
			return false;
		}
	}
	if (mState == CACHE_POST)
	{
		mCachedSize = mFormattedImage.notNull() ? mFormattedImage->getDataSize() : 0;
			if ((mCachedSize >= mDesiredSize) || mHaveAllData)
			{
				mFetcher->mCacheServed += 1;
				llassert_always(mFormattedImage->getDataSize() > 0);
			mLoadedDiscard = mDesiredDiscard;
			if (mLoadedDiscard < 0)
			{
				LL_WARNS(LOG_TXT) << mID << " mLoadedDiscard is " << mLoadedDiscard
									<< ", should be >=0" << LL_ENDL;
			}
			enterDecode();
			mWriteToCacheState = NOT_WRITE ;
			LL_DEBUGS(LOG_TXT) << mID << ": Cached. Bytes: " << mFormattedImage->getDataSize()
								 << " Size: " << llformat("%dx%d",mFormattedImage->getWidth(),mFormattedImage->getHeight())
								 << " Desired Discard: " << mDesiredDiscard << " Desired Size: " << mDesiredSize << LL_ENDL;
			LLTextureFetch::sCacheHitRate.addValue(100.f);
			rankDecodeQueue();
			return false;
		}
		else
		{
			if (mUrl.compare(0, 7, "file://") == 0)
			{
				LL_WARNS(LOG_TXT) << mID << ": abort, failed to load local file " << mUrl << LL_ENDL;
				LLTextureCache::sReadErrors += 1;
				LL_INFOS("AllynLoad") << "cache leitura " << mID << " arquivo_local #" << LLTextureCache::sReadErrors << LL_ENDL;
				return true;
			}
			else
			{
				if (mCachedSize > 0)
				{
					mFetcher->mCachePartial += 1;
				}
				else
				{
					mFetcher->mCacheMiss += 1;
				}
				LL_DEBUGS(LOG_TXT) << mID << ": Not in Cache" << LL_ENDL;
				setState(LOAD_FROM_NETWORK);
			}
			LLTextureFetch::sCacheHitRate.addValue(0.f);
		}
	}
	if (mState == LOAD_FROM_NETWORK)
	{
		static LLCachedControl<bool> use_http(gSavedSettings,"ImagePipelineUseHTTP");
		bool is_sl = gHippoGridManager->getConnectedGrid()->isSecondLife();
		if ((is_sl || use_http) && mCanUseHTTP && mUrl.empty())
		{
			LLViewerRegion* region = NULL;
			if (mHost == LLHost::invalid)
				region = gAgent.getRegion();
			else
				region = LLWorld::getInstance()->getRegion(mHost);
			if (region)
			{
				std::string http_url = region->getViewerAssetUrl();
				if (http_url.empty()) http_url = region->getCapability("GetTexture");
				if (!http_url.empty())
				{
					if (mFTType != FTT_DEFAULT)
					{
						LL_WARNS(LOG_TXT) << "trying to seek a non-default texture on the sim. Bad! mFTType: " << mFTType << LL_ENDL;
					}
					mUrl = http_url + "/?texture_id=" + mID.asString().c_str();
					LL_DEBUGS(LOG_TXT) << "Texture URL: " << mUrl << LL_ENDL;
					mWriteToCacheState = CAN_WRITE ;
					mPerServicePtr = AIPerService::instance(AIPerService::extract_canonical_servicename(http_url));
				}
				else
				{
					LL_DEBUGS(LOG_TXT) << "Texture not available via HTTP: empty URL." << LL_ENDL;
				}
			}
			else
			{
				LL_DEBUGS(LOG_TXT) << "Texture not available via HTTP: no region " << mUrl << LL_ENDL;
			}
		}
		else if (mFTType == FTT_SERVER_BAKE)
		{
			mWriteToCacheState = CAN_WRITE;
		}
		if (!mUrl.empty() && SGHostBlackList::isBlacklisted(mUrl)){
			LL_DEBUGS("Texture") << mID << "Blacklisted" << LL_ENDL;
			mCanUseHTTP = false;
		}
		if (mCanUseHTTP && !mUrl.empty())
		{
			setState(SEND_HTTP_REQ);
			setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
			if(mWriteToCacheState != NOT_WRITE)
			{
				mWriteToCacheState = CAN_WRITE ;
			}
		}
		else if (mUrl.empty() && mCanUseHTTP && (is_sl || use_http))
		{
			setPriority(FETCH_WAIT_PRIORITY);
			return false;
		}
		else
		{
			LL_DEBUGS(LOG_TXT) << mID << " abort: HTTP texture unavailable" << LL_ENDL;
			return true;
		}
	}
	if (mState == LOAD_FROM_SIMULATOR)
	{
		if (mFormattedImage.isNull())
		{
			mFormattedImage = new LLImageJ2C;
		}
		if (processSimulatorPackets())
		{
			LL_DEBUGS(LOG_TXT) << mID << ": Loaded from Sim. Bytes: " << mFormattedImage->getDataSize() << LL_ENDL;
			mFetcher->removeFromNetworkQueue(this, false);
			if (mFormattedImage.isNull() || !mFormattedImage->getDataSize())
			{
				LL_WARNS(LOG_TXT) << mID << " processSimulatorPackets() failed to load buffer" << LL_ENDL;
				return true;
			}
			if (mLoadedDiscard < 0)
			{
				LL_WARNS(LOG_TXT) << mID << " mLoadedDiscard is " << mLoadedDiscard
									<< ", should be >=0" << LL_ENDL;
			}
			enterDecode();
			rankDecodeQueue();
			llassert_always(strstr(mUrl.c_str(), "map.secondlife") == NULL);
			mWriteToCacheState = SHOULD_WRITE;
			recordTextureDone(false);
		}
		else
		{
			llassert(mFetcher->mNetworkQueue.find(mID) != mFetcher->mNetworkQueue.end());
			setPriority(FETCH_WAIT_PRIORITY);
		}
		return false;
	}
	if (mState == SEND_UDP_REQ)
	{
		if (! mCanUseNET)
		{
			LL_WARNS("Texture") << mID << " abort: SEND_UDP_REQ but !mCanUseNet" << LL_ENDL;
			return true ;
		}
		LL_DEBUGS("Texture") << mID << " sending to UDP fetch. mSentRequest=" << mSentRequest << " mCanUseNET = " << mCanUseNET << LL_ENDL;
		mRequestedSize = mDesiredSize;
		mRequestedDiscard = mDesiredDiscard;
		mSentRequest = QUEUED;
		mFetcher->addToNetworkQueue(this);
		recordTextureStart(false);
		setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
		setState(WAIT_UDP_REQ);
	}
	if (mState == WAIT_UDP_REQ)
	{
		if (! mCanUseNET)
		{
			LL_WARNS("Texture") << mID << " abort: SEND_UDP_REQ but !mCanUseNet" << LL_ENDL;
			return true ;
		}
		llassert(mFetcher->mNetworkQueue.find(mID) != mFetcher->mNetworkQueue.end());
		setPriority(FETCH_WAIT_PRIORITY);
		return false;
	}
	if (mState == SEND_HTTP_REQ)
	{
		if (! mCanUseHTTP)
		{
			LL_WARNS(LOG_TXT) << mID << " abort: SEND_HTTP_REQ but !mCanUseHTTP" << LL_ENDL;
			return true ;
		}
		S32 cur_size = 0;
		if (mFormattedImage.notNull())
		{
			cur_size = mFormattedImage->getDataSize();
			if (mFormattedImage->getDiscardLevel() == 0)
			{
				mFetcher->removeFromNetworkQueue(this, false);
				if (cur_size > 0)
				{
					mLoadedDiscard = mFormattedImage->getDiscardLevel();
					if (mLoadedDiscard < 0)
					{
						LL_WARNS(LOG_TXT) << mID << " mLoadedDiscard is " << mLoadedDiscard
											<< ", should be >=0" << LL_ENDL;
					}
					enterDecode();
					rankDecodeQueue();
					return false;
				}
				else
				{
					LL_WARNS(LOG_TXT) << mID << " SEND_HTTP_REQ abort: cur_size " << cur_size << " <=0" << LL_ENDL;
						return true ;
				}
			}
		}
		bool avatar_bake = mFTType == FTT_SERVER_BAKE || mFTType == FTT_HOST_BAKE;
		U32 rank = mInterface ? (U32)AllynAssetRank::URGENT + 1u : (mUrgent ? (U32)AllynAssetRank::URGENT : AllynAssetRank::fetchRank(mScreenPixels, mFinestDecoded >= 0, avatar_bake, mPriorityDistance, gAgentCamera.mDrawDistance));
		const bool world_tex = !mUrgent && !mAvatarWear && !mInterface && !avatar_bake;
		const S32 http_inflight = mFetcher->getNumHTTPRequests();
		const S32 tex_water = mFetcher->textureHttpWater();
		const S32 world_http_cap = ((S32)mFetcher->mWearFirstWaiting > 0) ? llmax(12, tex_water - 8) : tex_water;
		if (world_tex && http_inflight >= world_http_cap)
		{
			mFetcher->mHttpBlockWorld += 1;
			mFetcher->clearHttpWait(mHttpWaitRank, mHttpWaiting);
			setPriority(parkedFetchPriority(rank));
			return false;
		}
		if (!mUrgent && http_inflight >= tex_water)
		{
			mFetcher->clearHttpWait(mHttpWaitRank, mHttpWaiting);
			setPriority(parkedFetchPriority(rank));
			return false;
		}
		mFetcher->noteHttpWait(mHttpWaitRank, mHttpWaiting, rank);
		LLPointer<AIPerService::Approvement> approved = AIPerService::approveHTTPRequestFor(mPerServicePtr, cap_texture);
		if (!approved)
		{
			mFetcher->mYieldApprove += 1;
			setPriority(parkedFetchPriority(rank));
			return false ;
		}
		mFetcher->removeFromNetworkQueue(this, false);
		mRequestedSize = mDesiredSize;
		mRequestedDiscard = mDesiredDiscard;
		mRequestedSize -= cur_size;
		mRequestedOffset = cur_size;
		if (mRequestedOffset)
		{
			mRequestedOffset -= 1;
			mRequestedSize += 1;
		}
		if (mUrl.empty())
		{
			LL_WARNS() << "HTTP GET request failed for " << mID << LL_ENDL;
			resetFormattedData();
			++mHTTPFailCount;
			mFetcher->clearHttpWait(mHttpWaitRank, mHttpWaiting);
			return true;
		}
		mRequestedTimer.reset();
		mLoaded = FALSE;
		mGetStatus = 0;
		mGetReason.clear();
		LL_DEBUGS(LOG_TXT) << "HTTP GET: " << mID << " Offset: " << mRequestedOffset
									 << " Bytes: " << mRequestedSize
									 << LL_ENDL;
		AIHTTPHeaders headers("Accept", "image/x-j2c");
		if (mRequestedOffset > 0 || mRequestedSize > 0)
		{
			int const range_end = mRequestedOffset + mRequestedSize - 1;
			char const* const range_format = (range_end >= HTTP_REQUESTS_RANGE_END_MAX) ? "bytes=%d-" : "bytes=%d-%d";
			headers.addHeader("Range", llformat(range_format, mRequestedOffset, range_end));
		}
		LLHTTPClient::request(mUrl, LLHTTPClient::HTTP_GET, NULL,
			new HTTPGetResponder( mFTType, mFetcher, mID, LLTimer::getTotalTime(), mRequestedSize, mRequestedOffset),
			headers, approved DEBUG_CURLIO_PARAM(debug_off), keep_alive, no_does_authentication, allow_compressed_reply, NULL, 0, NULL);
		mFetcher->clearHttpWait(mHttpWaitRank, mHttpWaiting);
		mFetcher->addToHTTPQueue(mID);
		recordTextureStart(true);
		setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
		setState(WAIT_HTTP_REQ);
	}
	if (mState == WAIT_HTTP_REQ)
	{
		if (mLoaded)
		{
			S32 cur_size = mFormattedImage.notNull() ? mFormattedImage->getDataSize() : 0;
			if (mRequestedSize < 0)
			{
				S32 max_attempts;
				switch(mGetStatus)
				{
#define HTTP_CASE(name) case name: LL_DEBUGS("TexDebug") << mID << " status = " << mGetStatus << " (" << #name << ")" << " Failcount = " << mHTTPFailCount << LL_ENDL; break;
				HTTP_CASE(HTTP_CONTINUE)
				HTTP_CASE(HTTP_SWITCHING_PROTOCOLS)
				HTTP_CASE(HTTP_OK)
				HTTP_CASE(HTTP_CREATED)
				HTTP_CASE(HTTP_ACCEPTED)
				HTTP_CASE(HTTP_NON_AUTHORITATIVE_INFORMATION)
				HTTP_CASE(HTTP_NO_CONTENT)
				HTTP_CASE(HTTP_RESET_CONTENT)
				HTTP_CASE(HTTP_PARTIAL_CONTENT)
				HTTP_CASE(HTTP_MULTIPLE_CHOICES)
				HTTP_CASE(HTTP_MOVED_PERMANENTLY)
				HTTP_CASE(HTTP_FOUND)
				HTTP_CASE(HTTP_SEE_OTHER)
				HTTP_CASE(HTTP_NOT_MODIFIED)
				HTTP_CASE(HTTP_USE_PROXY)
				HTTP_CASE(HTTP_TEMPORARY_REDIRECT)
				HTTP_CASE(HTTP_BAD_REQUEST)
				HTTP_CASE(HTTP_UNAUTHORIZED)
				HTTP_CASE(HTTP_PAYMENT_REQUIRED)
				HTTP_CASE(HTTP_FORBIDDEN)
				HTTP_CASE(HTTP_NOT_FOUND)
				HTTP_CASE(HTTP_METHOD_NOT_ALLOWED)
				HTTP_CASE(HTTP_NOT_ACCEPTABLE)
				HTTP_CASE(HTTP_PROXY_AUTHENTICATION_REQUIRED)
				HTTP_CASE(HTTP_REQUEST_TIME_OUT)
				HTTP_CASE(HTTP_CONFLICT)
				HTTP_CASE(HTTP_GONE)
				HTTP_CASE(HTTP_LENGTH_REQUIRED)
				HTTP_CASE(HTTP_PRECONDITION_FAILED)
				HTTP_CASE(HTTP_REQUEST_ENTITY_TOO_LARGE)
				HTTP_CASE(HTTP_REQUEST_URI_TOO_LARGE)
				HTTP_CASE(HTTP_UNSUPPORTED_MEDIA_TYPE)
				HTTP_CASE(HTTP_REQUESTED_RANGE_NOT_SATISFIABLE)
				HTTP_CASE(HTTP_EXPECTATION_FAILED)
				HTTP_CASE(HTTP_INTERNAL_SERVER_ERROR)
				HTTP_CASE(HTTP_NOT_IMPLEMENTED)
				HTTP_CASE(HTTP_BAD_GATEWAY)
				HTTP_CASE(HTTP_SERVICE_UNAVAILABLE)
				HTTP_CASE(HTTP_GATEWAY_TIME_OUT)
				HTTP_CASE(HTTP_VERSION_NOT_SUPPORTED)
				HTTP_CASE(HTTP_INTERNAL_ERROR_LOW_SPEED)
				HTTP_CASE(HTTP_INTERNAL_ERROR_CURL_LOCKUP)
				HTTP_CASE(HTTP_INTERNAL_ERROR_CURL_BADSOCKET)
				HTTP_CASE(HTTP_INTERNAL_ERROR_CURL_TIMEOUT)
				HTTP_CASE(HTTP_INTERNAL_ERROR_CURL_OTHER)
				HTTP_CASE(HTTP_INTERNAL_ERROR_OTHER)
				default:
					LL_DEBUGS("TexDebug") << mID << " status = " << mGetStatus << " (?)" << " Failcount = " << mHTTPFailCount << LL_ENDL; break;
				}
				if (mGetStatus == HTTP_NOT_FOUND || mGetStatus == HTTP_INTERNAL_ERROR_CURL_TIMEOUT || mGetStatus == HTTP_INTERNAL_ERROR_LOW_SPEED)
				if (mGetStatus == HTTP_FORBIDDEN && mFTType != FTT_SERVER_BAKE && mFTType != FTT_HOST_BAKE && mFTType != FTT_MAP_TILE)
				{
					mCanUseHTTP = false;
					mCanUseNET = true;
					resetFormattedData();
					setState(SEND_UDP_REQ);
					setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
					LL_INFOS("AllynLoad") << "http 403 " << mID << " sim" << LL_ENDL;
					return false;
				}
				{
					mHTTPFailCount = max_attempts = 1;
					if(mGetStatus == HTTP_NOT_FOUND)
					{
						if (mFTType != FTT_MAP_TILE)
						{
							LL_WARNS(LOG_TXT) << "Texture missing from server (404): " << mUrl << LL_ENDL;
						}
						if(mWriteToCacheState == NOT_WRITE)
						{
							resetFormattedData();
							setState(DONE);
							if (mFTType != FTT_MAP_TILE)
							{
								LL_WARNS(LOG_TXT) << mID << " abort: WAIT_HTTP_REQ not found" << LL_ENDL;
							}
							return true;
						}
					}
					else if (mGetStatus == HTTP_INTERNAL_ERROR_CURL_TIMEOUT || mGetStatus == HTTP_INTERNAL_ERROR_LOW_SPEED)
					{
						if (mGetStatus == HTTP_INTERNAL_ERROR_CURL_TIMEOUT)
						{
							LL_WARNS() << "No response from server (HTTP_INTERNAL_ERROR_CURL_TIMEOUT): " << mUrl << LL_ENDL;
						}
						else
						{
							LL_WARNS() << "Slow response from server (HTTP_INTERNAL_ERROR_LOW_SPEED): " << mUrl << LL_ENDL;
						}
						SGHostBlackList::add(mUrl, 60.0, mGetStatus);
					}
					LL_INFOS("Texture") << mID << " aborted HTTP texture fetch" << LL_ENDL;
					resetFormattedData();
					return true;
				}
				else if (mGetStatus == HTTP_SERVICE_UNAVAILABLE)
				{
					++mHTTPFailCount;
					max_attempts = mHTTPFailCount+1;
					LL_INFOS_ONCE("Texture") << "Texture server busy (503): " << mUrl << LL_ENDL;
				}
				else if (mGetStatus == HTTP_REQUESTED_RANGE_NOT_SATISFIABLE)
				{
					mHaveAllData = TRUE;
					max_attempts = mHTTPFailCount+1;
				}
				else
				{
					const S32 HTTP_MAX_RETRY_COUNT = 3;
					max_attempts = HTTP_MAX_RETRY_COUNT + 1;
					++mHTTPFailCount;
					if (!is_internal_http_error(mGetStatus))
					{
						LL_INFOS() << "HTTP GET failed for: " << mUrl
								<< " Status: " << mGetStatus << " Reason: '" << mGetReason << "'"
								<< " Attempt:" << mHTTPFailCount+1 << "/" << max_attempts << LL_ENDL;
					}
				}
				if (mHTTPFailCount >= max_attempts)
				{
					if (mFTType != FTT_SERVER_BAKE)
					{
						mUrl.clear();
					}
					if (cur_size > 0 && (mHTTPFailCount < (max_attempts+1)) )
					{
						mLoadedDiscard = mFormattedImage->getDiscardLevel();
						if (mLoadedDiscard < 0)
						{
							LL_WARNS(LOG_TXT) << mID << " mLoadedDiscard is " << mLoadedDiscard
											  << ", should be >=0" << LL_ENDL;
						}
						enterDecode();
						rankDecodeQueue();
						return false;
					}
					else
					{
						resetFormattedData();
						setState(DONE);
						LL_WARNS(LOG_TXT) <<  mID << " abort: fail harder" << LL_ENDL;
						return true;
					}
				}
				else
				{
					setState(SEND_HTTP_REQ);
					return false;
				}
			}
			if(mWriteToCacheState != NOT_WRITE && mFTType != FTT_SERVER_BAKE)
			{
				mUrl.clear();
			}
			if(mHttpBuffer.empty())
			{
				setState(DONE);
				LL_WARNS(LOG_TXT) << mID << " abort: no data received" << LL_ENDL;
				return true;
			}
			S32 append_size(mHttpBuffer.size());
			S32 total_size(cur_size + append_size);
			S32 src_offset(0);
			llassert_always(append_size == mRequestedSize);
			if (mHttpReplyOffset && mHttpReplyOffset != cur_size)
			{
				if ((S32)mHttpReplyOffset > cur_size)
				{
					LL_WARNS(LOG_TXT) << "Partial HTTP response produces break in image data for texture "
										<< mID << ".  Aborting load."  << LL_ENDL;
					setState(DONE);
					return true;
				}
				src_offset = cur_size - mHttpReplyOffset;
				append_size -= src_offset;
				total_size -= src_offset;
				mRequestedSize -= src_offset;
				mRequestedOffset += src_offset;
			}
			if (mFormattedImage.isNull())
			{
				std::string extension = gDirUtilp->getExtension(mUrl);
				mFormattedImage = LLImageFormatted::createFromType(LLImageBase::getCodecFromExtension(extension));
				if (mFormattedImage.isNull())
				{
					mFormattedImage = new LLImageJ2C;
				}
			}
			if (mHaveAllData)
			{
				mFileSize = total_size;
			}
			else
			{
				mFileSize = total_size + 1 ;
			}
			U8* buffer = (U8*)ALLOCATE_MEM(LLImageBase::getPrivatePool(), total_size);
			if (cur_size > 0)
			{
				memcpy(buffer, mFormattedImage->getData(), cur_size);
			}
			if (append_size > 0)
			{
				memcpy(buffer + cur_size, &mHttpBuffer[src_offset], append_size);
			}
			mFormattedImage->setData(buffer, total_size);
			std::vector<U8>().swap(mHttpBuffer);
			mHttpReplySize = 0;
			mHttpReplyOffset = 0;
			mLoadedDiscard = mRequestedDiscard;
			if (mLoadedDiscard < 0)
			{
				LL_WARNS(LOG_TXT) << mID << " mLoadedDiscard is " << mLoadedDiscard
									<< ", should be >=0" << LL_ENDL;
			}
			enterDecode();
			if(mWriteToCacheState != NOT_WRITE)
			{
				mWriteToCacheState = SHOULD_WRITE ;
			}
			rankDecodeQueue();
			return false;
		}
		else
		{
			if (!mLoaded)
			{
				setPriority(FETCH_WAIT_PRIORITY);
			}
			return false;
		}
	}
	if (mState == DECODE_IMAGE)
	{
		static LLCachedControl<bool> textures_decode_disabled(gSavedSettings,"TextureDecodeDisabled");
		if (textures_decode_disabled)
		{
			releaseFirstWait();
			releaseFirstComplete();
			setState(DONE);
			return true;
		}
		if (mDesiredDiscard < 0)
		{
			releaseFirstWait();
			releaseFirstComplete();
			setState(DONE);
			LL_DEBUGS(LOG_TXT) << mID << " DECODE_IMAGE abort: desired discard " << mDesiredDiscard << "<0" << LL_ENDL;
			return true;
		}
		if (mFormattedImage->getDataSize() <= 0)
		{
			LL_WARNS(LOG_TXT) << "Decode entered with invalid mFormattedImage. ID = " << mID << LL_ENDL;
			releaseFirstWait();
			releaseFirstComplete();
			setState(DONE);
			LL_DEBUGS(LOG_TXT) << mID << " DECODE_IMAGE abort: (mFormattedImage->getDataSize() <= 0)" << LL_ENDL;
			return true;
		}
		if (!mUrgent && !mInterface && mScreenPixels < 1.f && mPriorityDistance < 0.f
			&& mRequestedTimer.getElapsedTimeF32() < FETCH_UNPLACED_WAIT)
		{
			releaseFirstWait();
			releaseFirstComplete();
			setPriority(FETCH_WAIT_PRIORITY);
			return false;
		}
		if (!mHaveAllData)
		{
			fitLoadedDiscard();
		}
		llassert_always(mFormattedImage.notNull());
		bool j2c = mFormattedImage->getCodec() == IMG_CODEC_J2C;
		S32 discard = discardForDecode(mHaveAllData != FALSE, j2c, mLoadedDiscard, mDesiredDiscard);
		if (j2c && mFinestDecoded < 0)
		{
			S32 full_w = mFormattedImage->getWidth();
			S32 full_h = mFormattedImage->getHeight();
			if (full_w <= 0 || full_h <= 0)
			{
				mFormattedImage->updateData();
				full_w = mFormattedImage->getWidth();
				full_h = mFormattedImage->getHeight();
			}
			F32 extent = firstDecodeExtent(mAvatarWear);
			discard = coarseDiscard(full_w, full_h, discard, extent);
		}
		mLoadedDiscard = discard;
		if (mLoadedDiscard < 0)
		{
			LL_WARNS(LOG_TXT) << "Decode entered with invalid mLoadedDiscard. ID = " << mID << LL_ENDL;
			releaseFirstWait();
			releaseFirstComplete();
			setState(DONE);
			LL_DEBUGS(LOG_TXT) << mID << " DECODE_IMAGE abort: mLoadedDiscard < 0" << LL_ENDL;
			return true;
		}
		bool avatar_bake = mFTType == FTT_SERVER_BAKE || mFTType == FTT_HOST_BAKE;
		bool first = mNeedsFirstShow && mFinestDecoded < 0;
		bool priority_decode = mFinestDecoded < 0 || mUrgent || mInterface;
		DecodeStage stage = classifyDecodeStage(mFinestDecoded < 0, mHaveAllData != FALSE, discard, mFinestDecoded);
		bool refine = stage == DECODE_STAGE_REFINE;
		bool first_complete = stage == DECODE_STAGE_FIRST_COMPLETE;
		if (!priority_decode && !first_complete)
		{
			releaseFirstWait();
		}
		if (mFinestDecoded >= 0 && discard >= mFinestDecoded)
		{
			releaseFirstWait();
			releaseFirstComplete();
			if (mDesiredDiscard < mFinestDecoded && !mHaveAllData && !mUrl.empty() && mCanUseHTTP)
			{
				setState(SEND_HTTP_REQ);
				setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
				return false;
			}
			mFetcher->mSameLevelSkip += 1;
			setState(DONE);
			return false;
		}
		S32 slots = mFetcher->mDecodeSlots;
		if (slots < 1)
		{
			slots = 1;
		}
		bool slots_full = (S32)mFetcher->mDecodesInFlight >= slots;
		bool wear_waiting = (S32)mFetcher->mWearFirstWaiting > 0;
		bool early_waiting = (S32)mFetcher->mFirstShowWaiting > 0 || (S32)mFetcher->mFirstCompleteWaiting > 0;
		bool allow_starve = (U32)mFetcher->mRefineStarveSkip >= REFINE_STARVE_PROMOTE_AFTER;
		bool placed = mPriorityDistance >= 0.f || mAvatarWear;
		bool wait_priority = refine && !placed && early_waiting && !allow_starve;
		U32 pri_bits = getPriority() & LLWorkerThread::PRIORITY_HIGHBITS;
		bool promoted = pri_bits >= LLWorkerThread::PRIORITY_HIGH;
		bool defer_full = refine && discard <= 0 && !mInterface && !promoted;
		if (slots_full || (wait_priority && !promoted) || defer_full)
		{
			if (wait_priority)
			{
				diagDecode(DIAG_WAIT, "DECODE_WAIT", discard, -1, 0.f);
			}
			mFetcher->mYieldDecode += 1;
			if (refine)
			{
				mFetcher->mRefineYield += 1;
			}
			if (slots_full)
			{
				mFetcher->mYieldSlot += 1;
			}
			if (wait_priority && !promoted)
			{
				mFetcher->mYieldWait += 1;
			}
			if (defer_full)
			{
				mFetcher->mYieldFull += 1;
			}
			if (first)
			{
				holdFirstWait();
			}
			if (first_complete)
			{
				holdFirstComplete();
			}
			if (mAvatarWear && (mFinestDecoded < 0 || first_complete))
			{
				holdWearFirst();
			}
			if ((wait_priority && !promoted) || defer_full)
			{
				mFetcher->mYieldLow += 1;
				setPriority(FETCH_WAIT_PRIORITY);
			}
			else
			{
				mFetcher->mYieldRank += 1;
				setPriority(parkedFetchPriority(mWorkPriority));
			}
			return false;
		}
		if (refine && allow_starve && (mAvatarWear ? wear_waiting : early_waiting))
		{
			mFetcher->mStarvationPromote += 1;
			mFetcher->mRefineStarveSkip = 0;
		}
		if (refine && mAvatarWear && !wear_waiting && early_waiting)
		{
			mFetcher->mRefineWearWhileWorldFirst += 1;
		}
		releaseFirstWait();
		releaseFirstComplete();

		mRawImage = NULL;
		mAuxImage = NULL;
		U32 band = LLWorkerThread::PRIORITY_NORMAL;
		if (first || first_complete || avatar_bake || (mAvatarWear && mFinestDecoded < 0))
		{
			band = LLWorkerThread::PRIORITY_HIGH;
		}
		if (mUrgent)
		{
			band = LLWorkerThread::PRIORITY_URGENT;
		}
		if (mInterface && mUrl.compare(0, 7, "file://") == 0)
		{
			band = LLWorkerThread::PRIORITY_IMMEDIATE;
		}
		U32 pixels = (U32)mScreenPixels;
		if (pixels > (U32)LLWorkerThread::PRIORITY_LOWBITS)
		{
			pixels = (U32)LLWorkerThread::PRIORITY_LOWBITS;
		}
		mDecoded  = FALSE;
		setPriority(FETCH_WAIT_PRIORITY);
		setState(DECODE_IMAGE_UPDATE);
		LL_DEBUGS(LOG_TXT) << mID << ": Decoding. Bytes: " << mFormattedImage->getDataSize() << " Discard: " << discard
				<< " All Data: " << mHaveAllData << LL_ENDL;
		if (refine)
		{
			S32 waiting = (S32)mFetcher->mFirstShowWaiting;
			S32 waiting_complete = (S32)mFetcher->mFirstCompleteWaiting;
			mFetcher->mRefineStarted += 1;
			if (waiting > 0)
			{
				mFetcher->mRefineWhileFirst += 1;
			}
			if (waiting_complete > 0)
			{
				mFetcher->mRefineWhileComplete += 1;
			}
		}
		else if (first_complete)
		{
			mFetcher->mFirstCompleteStarted += 1;
		}
		else if (mFinestDecoded >= 0 && discard == mFinestDecoded)
		{
			mFetcher->mSameLevelDecode += 1;
			LL_WARNS("AllynRefine") << mID << " repeat decode " << discard << LL_ENDL;
		}
		mDiagDecodeTimer.reset();
		if (stage == DECODE_STAGE_FIRST)
		{
			diagDecode(DIAG_FIRST, "DECODE_FIRST", discard, discard, 0.f);
			if (j2c && discard > mDesiredDiscard)
			{
				diagDecode(DIAG_COARSE, "DECODE_COARSE", discard, discard, 0.f);
			}
		}
		else if (stage == DECODE_STAGE_FIRST_COMPLETE)
		{
			diagDecode(DIAG_FIRST_COMPLETE, "DECODE_FIRST_COMPLETE", discard, discard, 0.f);
		}
		else if (stage == DECODE_STAGE_REFINE)
		{
			diagDecode(DIAG_REFINE, "DECODE_REFINE", discard, discard, 0.f);
		}
		if (avatar_bake)
		{
			diagDecode(DIAG_BAKE, "DECODE_BAKE", discard, discard, 0.f);
		}
		beginDecode();
		mFetcher->mDecodeStarted += 1;
		if (mFTType == FTT_SERVER_BAKE || mFTType == FTT_HOST_BAKE)
		{
			mFetcher->mBakeDecodeStarted += 1;
		}
		mDecodeHandle = mFetcher->mImageDecodeThread->decodeImage(mFormattedImage, band | pixels, discard, mNeedsAux,
																  new DecodeResponder(mFetcher, mID, this));
	}
	if (mState == DECODE_IMAGE_UPDATE)
	{
		if (mDecoded)
		{
			if (mDecodedDiscard < 0)
			{
				LL_DEBUGS(LOG_TXT) << mID << ": Failed to Decode." << LL_ENDL;
				if (mCachedSize > 0 && !mInLocalCache && mRetryAttempt == 0)
				{
 					LL_WARNS(LOG_TXT) << mID << ": Decode of cached file failed (removed), retrying" << LL_ENDL;
					llassert_always(mDecodeHandle == 0);
					mFormattedImage = NULL;
					++mRetryAttempt;
					setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
					setState(INIT);
					return false;
				}
				else
				{
					setState(DONE);
				}
			}
			else
			{
				llassert_always(mRawImage.notNull());
				LL_DEBUGS(LOG_TXT) << mID << ": Decoded. Discard: " << mDecodedDiscard
						<< " Raw Image: " << llformat("%dx%d",mRawImage->getWidth(),mRawImage->getHeight()) << LL_ENDL;
				setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
				setState(WRITE_TO_CACHE);
			}
		}
		else
		{
			setPriority(FETCH_WAIT_PRIORITY);
			return false;
		}
	}
	if (mState == WRITE_TO_CACHE)
	{
		if (mWriteToCacheState != SHOULD_WRITE || mFormattedImage.isNull())
		{
			setState(DONE);
			return false;
		}
		S32 datasize = mFormattedImage->getDataSize();
		if (mFileSize < datasize)
		{
			if (mHaveAllData)
			{
				mFileSize = datasize;
			}
			else
			{
				mFileSize = datasize + 1;
			}
		}
		llassert_always(datasize);
		setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
		U32 cache_priority = mWorkPriority;
		mWritten = FALSE;
		setState(WAIT_ON_WRITE);
		++mCacheWriteCount;
		CacheWriteResponder* responder = new CacheWriteResponder(mFetcher, mID);
		if (mRawImage.notNull() && mDecodedDiscard >= 0 && mDiagCacheDiscard != mDecodedDiscard)
		{
			mDiagCacheDiscard = mDecodedDiscard;
			diagDecode(0, "DECODE_CACHE", mDecodedDiscard, mDecodedDiscard, 0.f);
		}
		mCacheWriteHandle = mFetcher->mTextureCache->writeToCache(mID, cache_priority,
																  mFormattedImage->getData(), datasize,
																  mFileSize, responder, mRawImage, mDecodedDiscard);
	}
	if (mState == WAIT_ON_WRITE)
	{
		if (writeToCacheComplete())
		{
			setState(DONE);
		}
		else
		{
			if (mDesiredDiscard < mDecodedDiscard)
			{
				mFetcher->mTextureCache->prioritizeWrite(mCacheWriteHandle);
			}
			setPriority(FETCH_WAIT_PRIORITY);
			return false;
		}
	}
	if (mState == DONE)
	{
		if (mDecodedDiscard >= 0 && mDesiredDiscard < mDecodedDiscard)
		{
			if (mHaveAllData && mFormattedImage.notNull() && mFormattedImage->getDataSize() > 0)
			{
				bool j2c = mFormattedImage->getCodec() == IMG_CODEC_J2C;
				S32 next = discardForDecode(true, j2c, mLoadedDiscard, mDesiredDiscard);
				S32 slots = mFetcher->mDecodeSlots;
				if (slots < 1)
				{
					slots = 1;
				}
				bool first_backlog = (S32)mFetcher->mFirstShowWaiting > slots
					|| (S32)mFetcher->mFirstCompleteWaiting > slots;
				bool placed = mPriorityDistance >= 0.f || mAvatarWear;
				if (!mUrgent && !mInterface && !placed && first_backlog && (mFinestDecoded < 0 || next < mFinestDecoded))
				{
					releaseFirstWait();
					releaseFirstComplete();
					setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
					return true;
				}
				if (mFinestDecoded < 0 || next < mFinestDecoded)
				{
					mLoadedDiscard = next;
					enterDecode();
					if (!mUrgent && !mInterface && placed && first_backlog)
					{
						setPriority(parkedFetchPriority(mWorkPriority));
					}
					else
					{
						setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
					}
					return false;
				}
				setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
				return true;
			}
			if (!mUrl.empty() && mCanUseHTTP)
			{
				setState(SEND_HTTP_REQ);
				setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
				return false;
			}
			setState(INIT);
			LL_DEBUGS(LOG_TXT) << mID << " more data requested, returning to INIT: "
							   << " mDecodedDiscard " << mDecodedDiscard << ">= 0 && mDesiredDiscard " << mDesiredDiscard
							   << "<" << " mDecodedDiscard " << mDecodedDiscard << LL_ENDL;
			setPriority(LLWorkerThread::PRIORITY_HIGH | mWorkPriority);
			return false;
		}
		else
		{
			setPriority(LLWorkerThread::PRIORITY_LOW | mWorkPriority);
			return true;
		}
	}
	return false;
}
void LLTextureFetchWorker::endWork(S32 param, bool aborted)
{
	if (mDecodeHandle != 0)
	{
		mFetcher->mImageDecodeThread->abortRequest(mDecodeHandle, false);
		mDecodeHandle = 0;
	}
	endDecode();
	releaseFirstWait();
	releaseFirstComplete();
	mFetcher->clearHttpWait(mHttpWaitRank, mHttpWaiting);
	mFormattedImage = NULL;
}
void LLTextureFetchWorker::finishWork(S32 param, bool completed)
{
	if (mCacheReadHandle != LLTextureCache::nullHandle())
	{
		mFetcher->mTextureCache->readComplete(mCacheReadHandle, true);
		mCacheReadHandle = LLTextureCache::nullHandle();
	}
	if (mCacheWriteHandle != LLTextureCache::nullHandle())
	{
		mFetcher->mTextureCache->writeComplete(mCacheWriteHandle, true);
		mCacheWriteHandle = LLTextureCache::nullHandle();
	}
}
bool LLTextureFetchWorker::deleteOK()
{
	bool delete_ok = true;
	if (mCacheReadHandle != LLTextureCache::nullHandle())
	{
		if (mFetcher->mTextureCache->readComplete(mCacheReadHandle, true))
		{
			mCacheReadHandle = LLTextureCache::nullHandle();
		}
		else
		{
			delete_ok = false;
		}
	}
	if (mCacheWriteHandle != LLTextureCache::nullHandle())
	{
		if (mFetcher->mTextureCache->writeComplete(mCacheWriteHandle))
		{
			mCacheWriteHandle = LLTextureCache::nullHandle();
		}
		else
		{
			delete_ok = false;
		}
	}
	if ((haveWork() &&
		 ((mState >= WRITE_TO_CACHE && mState <= WAIT_ON_WRITE))))
	{
		delete_ok = false;
	}
	return delete_ok;
}
void LLTextureFetchWorker::removeFromCache()
{
	if (!mInLocalCache)
	{
		mFetcher->mTextureCache->removeFromCache(mID);
	}
}
bool LLTextureFetchWorker::processSimulatorPackets()
{
	if (mFormattedImage.isNull() || mRequestedSize < 0)
	{
		llassert_always(mDecodeHandle == 0);
		mFormattedImage = NULL;
		return true;
	}
	if (mLastPacket >= mFirstPacket)
	{
		S32 buffer_size = mFormattedImage->getDataSize();
		for (S32 i = mFirstPacket; i<=mLastPacket; i++)
		{
			llassert_always(mPackets[i]);
			buffer_size += mPackets[i]->mSize;
		}
		bool have_all_data = mLastPacket >= mTotalPackets-1;
		if (mRequestedSize <= 0)
		{
			return true;
		}
		if (buffer_size >= mRequestedSize || have_all_data)
		{
			if (have_all_data)
			{
				mHaveAllData = TRUE;
			}
			S32 cur_size = mFormattedImage->getDataSize();
			if (buffer_size > cur_size)
			{
				U8* buffer = (U8*)ALLOCATE_MEM(LLImageBase::getPrivatePool(), buffer_size);
				S32 offset = 0;
				if (cur_size > 0 && mFirstPacket > 0)
				{
					memcpy(buffer, mFormattedImage->getData(), cur_size);
					offset = cur_size;
				}
				for (S32 i=mFirstPacket; i<=mLastPacket; i++)
				{
					memcpy(buffer + offset, mPackets[i]->mData, mPackets[i]->mSize);
					offset += mPackets[i]->mSize;
				}
				mFormattedImage->setData(buffer, buffer_size);
			}
			mLoadedDiscard = mRequestedDiscard;
			return true;
		}
	}
	return false;
}
S32 LLTextureFetchWorker::callbackHttpGet(U32 offset, U32 length,
										   const LLChannelDescriptors& channels,
										   const LLHTTPClient::ResponderBase::buffer_ptr_t& buffer,
										   bool partial, bool success)
{
	S32 data_size = 0 ;
	if (mState != WAIT_HTTP_REQ)
	{
		LL_WARNS(LOG_TXT) << "callbackHttpGet for unrequested fetch worker: " << mID
				<< " req=" << mSentRequest << " state= " << mState << LL_ENDL;
		return data_size;
	}
	if (mLoaded)
	{
		LL_WARNS(LOG_TXT) << "Duplicate callback for " << mID.asString() << LL_ENDL;
		return data_size;
	}
	if (success)
	{
		data_size = buffer->countAfter(channels.in(), NULL);
		LL_DEBUGS(LOG_TXT) << "HTTP RECEIVED: " << mID.asString() << " Bytes: " << data_size << LL_ENDL;
		if (data_size > 0)
		{
			LLViewerStatsRecorder::instance().textureFetch(data_size);
			llassert(mHttpBuffer.empty());
			mHttpBuffer.resize(data_size);
			buffer->readAfter(channels.in(), NULL, &mHttpBuffer[0], data_size);
			if (partial)
			{
				if (! offset && ! length)
				{
					mHttpReplySize = data_size;
					mHttpReplyOffset = mRequestedOffset;
				}
				else
				{
					mHttpReplySize = length;
					mHttpReplyOffset = offset;
				}
			}
			if (! partial)
			{
				if (data_size <= mRequestedOffset)
				{
					LL_WARNS(LOG_TXT) << "Fetched entire texture " << mID
										<< " when it was expected to be marked complete.  mImageSize:  "
										<< mFileSize << " datasize:  " << mFormattedImage->getDataSize()
										<< LL_ENDL;
				}
				mHaveAllData = TRUE;
				llassert_always(mDecodeHandle == 0);
				mFormattedImage = NULL;
			}
			else if (data_size < mRequestedSize)
			{
				mHaveAllData = TRUE;
			}
			else if (data_size > mRequestedSize)
			{
				LL_WARNS(LOG_TXT) << "data_size = " << data_size << " > requested: " << mRequestedSize << LL_ENDL;
				mHaveAllData = TRUE;
				llassert_always(mDecodeHandle == 0);
				mFormattedImage = NULL;
			}
		}
		else
		{
			mHaveAllData = TRUE;
		}
		mRequestedSize = data_size;
	}
	else
	{
		mRequestedSize = -1;
	}
	mLoaded = TRUE;
	setPriority(runnablePriority());
	LLViewerStatsRecorder::instance().log(0.2f);
	return data_size ;
}
void LLTextureFetchWorker::callbackCacheRead(bool success, LLImageFormatted* image,
											 S32 imagesize, BOOL islocal)
{
	LLMutexLock lock(&mWorkMutex);
	if (mState != LOAD_FROM_TEXTURE_CACHE)
	{
		return;
	}
	if (success)
	{
		llassert_always(imagesize >= 0);
		mFileSize = imagesize;
		mFormattedImage = image;
		mImageCodec = image->getCodec();
		mInLocalCache = islocal;
		if (mFileSize != 0 && mFormattedImage->getDataSize() >= mFileSize)
		{
			mHaveAllData = TRUE;
		}
	}
	mLoaded = TRUE;
	setPriority(runnablePriority());
}
void LLTextureFetchWorker::callbackCacheWrite(bool success)
{
	LLMutexLock lock(&mWorkMutex);
	if (mState != WAIT_ON_WRITE)
	{
		return;
	}
	if (success)
	{
		mFetcher->mCacheWriteOk += 1;
	}
	else
	{
		mFetcher->mCacheWriteFail += 1;
		U32 n = (U32)mFetcher->mCacheWriteFail;
		if (n <= 20 || (n % 50) == 0)
		{
			LL_INFOS("AllynLoad") << "cache gravacao " << mID << " recusada #" << n << LL_ENDL;
		}
	}
	mWritten = TRUE;
	setPriority(runnablePriority());
}
void LLTextureFetchWorker::callbackDecoded(bool success, LLImageRaw* raw, LLImageRaw* aux)
{
	LLMutexLock lock(&mWorkMutex);
	if (mDecodeHandle == 0)
	{
		return;
	}
	if (mState != DECODE_IMAGE_UPDATE)
	{
		mDecodeHandle = 0;
		endDecode();
		return;
	}
	llassert_always(mFormattedImage.notNull());
	mDecodeHandle = 0;
	endDecode();
	if (success)
	{
		llassert_always(raw);
		mRawImage = raw;
		mAuxImage = aux;
		S32 previous_discard = mFinestDecoded;
		mDecodedDiscard = mFormattedImage->getDiscardLevel();
		F32 decode_seconds = mDiagDecodeTimer.getElapsedTimeF32();
		if (mDiagCompleteDiscard != mDecodedDiscard)
		{
			mDiagCompleteDiscard = mDecodedDiscard;
			diagDecode(0, "DECODE_COMPLETE", mLoadedDiscard, mDecodedDiscard, decode_seconds);
		}
		if (mAvatarWear && previous_discard < 0)
		{
			U32 ms = (U32)(decode_seconds * 1000.f);
			mFetcher->mWearFirstCount += 1;
			mFetcher->mWearFirstMsSum += ms;
			if (decode_seconds < 1.f)
			{
				mFetcher->mWearFirstBucket0 += 1;
			}
			else if (decode_seconds < 3.f)
			{
				mFetcher->mWearFirstBucket1 += 1;
			}
			else if (decode_seconds < 10.f)
			{
				mFetcher->mWearFirstBucket2 += 1;
			}
			else
			{
				mFetcher->mWearFirstBucket3 += 1;
			}
		}
		if (previous_discard >= 0 && mDecodedDiscard < previous_discard)
		{
			if (mHaveAllData)
			{
				mFetcher->mRefineDecoded += 1;
				if (previous_discard == MAX_DISCARD_LEVEL && mDecodedDiscard == 0)
				{
					mFetcher->mRefineFull += 1;
				}
			}
			else
			{
				mFetcher->mFirstCompleteDecoded += 1;
			}
		}
		else if (previous_discard >= 0 && mDecodedDiscard >= previous_discard)
		{
			mFetcher->mSameLevelDecode += 1;
			LL_WARNS("AllynRefine") << mID << " mDecodedDiscard repeat " << mDecodedDiscard
				<< " previous " << previous_discard << LL_ENDL;
		}
		if (mFinestDecoded < 0 || mDecodedDiscard < mFinestDecoded)
		{
			mFinestDecoded = mDecodedDiscard;
		}
 		LL_DEBUGS(LOG_TXT) << mID << ": Decode Finished. Discard: " << mDecodedDiscard
							 << " Raw Image: " << llformat("%dx%d",mRawImage->getWidth(),mRawImage->getHeight()) << LL_ENDL;
	}
	else
	{
		if (mFormattedImage.notNull())
		{
			LL_WARNS(LOG_TXT) << "DECODE FAILED: id = " << mID << ", Discard = " << (S32)mFormattedImage->getDiscardLevel() << LL_ENDL;
		}
		else
		{
			LL_WARNS(LOG_TXT) << "DECODE FAILED: id = " << mID << ", mFormattedImage is Null!" << LL_ENDL;
		}
		removeFromCache();
		mDecodedDiscard = -1;
		diagDecode(DIAG_FAIL, "DECODE_COMPLETE", mLoadedDiscard, -1, mDiagDecodeTimer.getElapsedTimeF32());
	}
	mDecoded = TRUE;
	setPriority(runnablePriority());
	mCacheReadTime = mCacheReadTimer.getElapsedTimeF32();
}
bool LLTextureFetchWorker::writeToCacheComplete()
{
	if (mCacheWriteHandle != LLTextureCache::nullHandle())
	{
		if (!mWritten)
		{
			return false;
		}
		if (mFetcher->mTextureCache->writeComplete(mCacheWriteHandle))
		{
			mCacheWriteHandle = LLTextureCache::nullHandle();
		}
		else
		{
			return false;
		}
	}
	return true;
}
void LLTextureFetchWorker::recordTextureStart(bool is_http)
{
	if (! mMetricsStartTime.value())
	{
		mMetricsStartTime = LLViewerAssetStatsFF::get_timestamp();
	}
	LLViewerAssetStatsFF::record_enqueue_thread1(LLViewerAssetType::AT_TEXTURE,
												 is_http,
												 LLImageBase::TYPE_AVATAR_BAKE == mType);
}
void LLTextureFetchWorker::recordTextureDone(bool is_http)
{
	if (mMetricsStartTime.value())
	{
		LLViewerAssetStatsFF::record_response_thread1(LLViewerAssetType::AT_TEXTURE,
													  is_http,
													  LLImageBase::TYPE_AVATAR_BAKE == mType,
													  LLViewerAssetStatsFF::get_timestamp() - mMetricsStartTime);
		mMetricsStartTime = (U32Seconds)0;
	}
	LLViewerAssetStatsFF::record_dequeue_thread1(LLViewerAssetType::AT_TEXTURE,
												 is_http,
												 LLImageBase::TYPE_AVATAR_BAKE == mType);
}
LLTextureFetch::LLTextureFetch(LLTextureCache* cache, LLImageDecodeThread* imagedecodethread, bool threaded, bool qa_mode)
static bool allynApplyRevoke(S32& finest, S32& decoded, bool& raw, bool& decoded_flag, S32& diag, bool hold_raw, S32 dropped, S32 gpu)
{
	if (dropped < 0 || gpu < 0 || dropped >= gpu)
	{
		return false;
	}
	if (diag == dropped)
	{
		diag = -1;
	}
	if (hold_raw)
	{
		if (finest >= 0 && finest < gpu)
		{
			finest = gpu;
		}
	}
	else if (decoded == dropped)
	{
		raw = false;
		decoded = -1;
		decoded_flag = false;
		if (finest >= 0 && finest < gpu)
		{
			finest = gpu;
		}
	}
	else if (raw && decoded >= 0 && decoded < gpu)
	{
		finest = decoded;
	}
	else if (finest >= 0 && finest < gpu)
	{
		finest = gpu;
	}
	return true;
}
static bool allynRevokeSelfTest()
{
	S32 finest = 0;
	S32 decoded = 0;
	bool raw = true;
	bool decoded_flag = true;
	S32 diag = 0;
	bool applied = allynApplyRevoke(finest, decoded, raw, decoded_flag, diag, false, 0, 4);
	bool redecode = !(finest >= 0 && 0 >= finest);
	bool cancel_ok = applied && finest == 4 && decoded == -1 && !raw && !decoded_flag && diag == -1 && redecode;
	finest = 0;
	decoded = 0;
	raw = true;
	decoded_flag = true;
	diag = 0;
	applied = allynApplyRevoke(finest, decoded, raw, decoded_flag, diag, false, 0, 0);
	bool keep_ok = !applied && finest == 0 && decoded == 0 && raw && decoded_flag && diag == 0 && (finest >= 0 && 0 >= finest);
	bool refine_ok = !(4 >= 0 && 0 >= 4);
	finest = 0;
	decoded = 0;
	raw = true;
	decoded_flag = true;
	diag = 0;
	applied = allynApplyRevoke(finest, decoded, raw, decoded_flag, diag, true, 0, 4);
	bool hold_ok = applied && finest == 4 && decoded == 0 && raw && decoded_flag && diag == -1;
	return cancel_ok && keep_ok && refine_ok && hold_ok;
}
void LLTextureFetch::revokeDiscardedRaw(const LLUUID& id, S32 dropped_discard, S32 gpu_discard)
{
	S32 finest = 0;
	S32 decoded = dropped_discard;
	bool raw = true;
	bool decoded_flag = true;
	S32 diag = dropped_discard;
	LLTextureFetchWorker* worker = getWorker(id);
	bool hold_raw = false;
	if (worker)
	{
		worker->lockWorkMutex();
		finest = worker->mFinestDecoded;
		decoded = worker->mDecodedDiscard;
		raw = worker->mRawImage.notNull();
		decoded_flag = worker->mDecoded;
		diag = worker->mDiagCompleteDiscard;
		hold_raw = worker->mState == LLTextureFetchWorker::DECODE_IMAGE_UPDATE && !worker->mDecoded;
	}
	bool applied = allynApplyRevoke(finest, decoded, raw, decoded_flag, diag, hold_raw, dropped_discard, gpu_discard);
	if (worker)
	{
		if (applied)
		{
			worker->mFinestDecoded = finest;
			worker->mDecodedDiscard = decoded;
			worker->mDiagCompleteDiscard = diag;
			worker->mRevokeAwaitGpu = true;
			if (!raw)
			{
				worker->mRawImage = NULL;
				worker->mAuxImage = NULL;
				if (worker->mState == LLTextureFetchWorker::DECODE_IMAGE_UPDATE)
				{
					worker->mDecoded = TRUE;
					worker->mDecodedDiscard = -1;
					if (worker->mRetryAttempt < 1)
					{
						worker->mRetryAttempt = 1;
					}
				}
				else
				{
					worker->mDecoded = FALSE;
				}
			}
			LL_INFOS("AllynLoad") << "bruto recusado " << id
				<< " drop=" << dropped_discard
				<< " gpu=" << gpu_discard
				<< " finest=" << worker->mFinestDecoded
				<< LL_ENDL;
		}
		worker->unlockWorkMutex();
	}
}
void LLTextureFetch::noteUploadedDiscard(const LLUUID& id, S32 discard)
{
	if (discard < 0)
	{
		return;
	}
	LLTextureFetchWorker* worker = getWorker(id);
	if (!worker)
	{
		return;
	}
	worker->lockWorkMutex();
	if (worker->mRevokeAwaitGpu)
	{
		worker->mRevokeAwaitGpu = false;
		LL_INFOS("AllynLoad") << "gpu envia " << id << " discard=" << discard << " apos recusa" << LL_ENDL;
	}
	bool finer_held = worker->mRawImage.notNull() && worker->mDecodedDiscard >= 0 && worker->mDecodedDiscard < discard;
	if (!finer_held)
	{
		worker->mFinestDecoded = discard;
	}
	worker->unlockWorkMutex();
}
	: LLWorkerThread("TextureFetch", threaded, true),
	  mDebugCount(0),
	  mDebugPause(FALSE),
	  mPacketCount(0),
	  mBadPacketCount(0),
	  mTextureCache(cache),
	  mImageDecodeThread(imagedecodethread),
	  mTotalHTTPRequests(0),
	  mQAMode(qa_mode),
	  mTotalCacheReadCount(0U),
	  mTotalCacheWriteCount(0U),
	  mHttpOkCount(0),
	  mHttpPartialCount(0),
	  mHttpForbiddenCount(0),
	  mHttpNotFoundCount(0),
	  mHttpOtherFailCount(0),
	mHttpMapFailCount(0),
	mHttpTextureBytes(0),
	mCacheServed(0),
	mCachePartial(0),
	mCacheMiss(0),
	mCacheSkipped(0),
	mCacheWriteOk(0),
	mCacheWriteFail(0),
	mDecodeSlots(imagedecodethread ? imagedecodethread->getDecodeSlots() : 1),
	mDecodesInFlight(0),
	mFirstShowWaiting(0),
	mFirstCompleteWaiting(0),
	mWearFirstWaiting(0),
	mWearFirstCount(0),
	mWearFirstMsSum(0),
	mWearFirstBucket0(0),
	mWearFirstBucket1(0),
	mWearFirstBucket2(0),
	mWearFirstBucket3(0),
	mHttpSendWaiting(0),
	mHttpBlockWorld(0),
	mYieldMesh(0),
	mYieldApprove(0),
	mYieldDecode(0),
	mDecodeStarted(0),
	mBakeDecodeStarted(0),
	mBakeMeshYield(0),
	mWakeHttp(0),
	mWakeDecode(0),
	mWakeDecodeSelf(0),
	mWakeDecodeWear(0),
	mWakeDecodeWorld(0),
	mFirstCompleteStarted(0),
	mFirstCompleteDecoded(0),
	mRefineStarted(0),
	mRefineDecoded(0),
	mRefineFull(0),
	mRefineWhileFirst(0),
	mRefineWhileComplete(0),
	mRefineWearWhileWorldFirst(0),
	mRefineYield(0),
	mYieldSlot(0),
	mYieldWait(0),
	mYieldFull(0),
	mYieldLow(0),
	mYieldRank(0),
	mRefineStarveSkip(0),
	mStarvationPromote(0),
	mSameLevelSkip(0),
	mSameLevelDecode(0),
	mViewerAccept(0),
	mGpuReplace(0),
	mGpuOk(0),
	mGpuFail(0),
	mGpuSkip(0)
{
	mTextureInfo.setUpLogging(gSavedSettings.getBOOL("LogTextureDownloadsToViewerLog"), gSavedSettings.getBOOL("LogTextureDownloadsToSimulator"), U32Bytes(gSavedSettings.getU32("TextureLoggingThreshold")));
}
	if (allynRevokeSelfTest())
	{
		LL_INFOS("AllynLoad") << "revoke teste ok" << LL_ENDL;
	}
	else
	{
		LL_WARNS("AllynLoad") << "revoke teste falhou" << LL_ENDL;
	}
LLTextureFetch::~LLTextureFetch()
{
	clearDeleteList() ;
	while (! mCommands.empty())
	{
		TFRequest * req(mCommands.front());
		mCommands.pop_front();
		delete req;
	}
}
void LLTextureFetchWorker::fitLoadedDiscard()
{
	if (mHaveAllData || mFormattedImage.isNull() || mFormattedImage->getCodec() != IMG_CODEC_J2C)
	{
		return;
	}
	LLImageJ2C* j2c = dynamic_cast<LLImageJ2C*>(mFormattedImage.get());
	if (!j2c)
	{
		return;
	}
	if (j2c->getWidth() <= 0 || j2c->getHeight() <= 0)
	{
		if (!j2c->updateData())
		{
			return;
		}
	}
	S32 w = j2c->getWidth();
	S32 h = j2c->getHeight();
	if (w <= 0 || h <= 0)
	{
		return;
	}
	S32 want = mDesiredDiscard;
	if (mScreenPixels > 0.f)
	{
		want = discardForPixels((F32)llmax(w, h), mScreenPixels);
	}
	if (want < 0)
	{
		want = 0;
	}
	if (want > MAX_DISCARD_LEVEL)
	{
		want = MAX_DISCARD_LEVEL;
	}
	S32 decode_at = want;
	S32 have = j2c->getDataSize();
	while (decode_at < MAX_DISCARD_LEVEL && (decode_at == 0 || j2c->calcDataSize(decode_at) > have))
	{
		++decode_at;
	}
	mLoadedDiscard = decode_at;
	if (want <= 0)
	{
		mDesiredDiscard = 0;
		mDesiredSize = MAX_IMAGE_DATA_SIZE;
	}
	else
	{
		if (want > MAX_DISCARD_LEVEL)
		{
			want = MAX_DISCARD_LEVEL;
		}
		S32 comp = j2c->getComponents();
		if (comp <= 0)
		{
			comp = 3;
		}
		S32 bytes = LLImageJ2C::calcDataSizeJ2C(w, h, comp, want);
		mDesiredDiscard = want;
		if (bytes > mDesiredSize)
		{
			mDesiredSize = bytes;
		}
	}
}
bool LLTextureFetch::createRequest(FTType f_type, const std::string& url, const LLUUID& id, const LLHost& host, F32 priority,
								   S32 w, S32 h, S32 c, S32 desired_discard, bool needs_aux, bool can_use_http, F32 screen_px,
								   bool first_show, bool urgent, bool interface_image, bool avatar_wear)
{
	if (mDebugPause)
	{
		return false;
	}
	if (f_type == FTT_SERVER_BAKE)
	{
		LL_DEBUGS("Avatar") << " requesting " << id << " " << w << "x" << h << " discard " << desired_discard << " type " << f_type << LL_ENDL;
	}
	LLTextureFetchWorker* worker = getWorker(id) ;
	if (worker)
	{
		if (worker->mHost != host)
		{
			LL_WARNS(LOG_TXT) << "LLTextureFetch::createRequest " << id << " called with multiple hosts: "
					<< host << " != " << worker->mHost << LL_ENDL;
			removeRequest(worker, true);
			worker = NULL;
			return false;
		}
	}
	S32 desired_size;
	std::string exten = gDirUtilp->getExtension(url);
    if ((f_type == FTT_SERVER_BAKE) && !url.empty() && !exten.empty() && (LLImageBase::getCodecFromExtension(exten) != IMG_CODEC_J2C))
	{
		llassert(!url.empty() && (!exten.empty() && LLImageBase::getCodecFromExtension(exten) != IMG_CODEC_J2C));
		LL_DEBUGS(LOG_TXT) << "full request for " << id << " texture is FTT_SERVER_BAKE" << LL_ENDL;
		desired_size = MAX_IMAGE_DATA_SIZE;
		desired_discard = 0;
	}
	else if (!url.empty() && (!exten.empty() && LLImageBase::getCodecFromExtension(exten) != IMG_CODEC_J2C))
	{
		LL_DEBUGS(LOG_TXT) << "full request for " << id << " exten is not J2C: " << exten << LL_ENDL;
		desired_size = MAX_IMAGE_DATA_SIZE;
		desired_discard = 0;
	}
	else if (w > 0 && h > 0)
	{
		if (c <= 0)
		{
			c = 3;
		}
		if (desired_discard <= 0)
		{
			desired_size = MAX_IMAGE_DATA_SIZE;
			desired_discard = 0;
		}
		else
		{
			desired_size = LLImageJ2C::calcDataSizeJ2C(w, h, c, desired_discard);
		}
	}
	else
	{
		desired_size = firstRequestBytes(screen_px);
		desired_discard = firstRequestDiscard(screen_px);
	}
	if (worker)
	{
		if (worker->wasAborted())
		{
			return false;
		}
		worker->lockWorkMutex();
		worker->mActiveCount++;
		worker->mNeedsAux = needs_aux;
		worker->setImagePriority(priority);
		worker->mScreenPixels = screen_px;
		worker->mNeedsFirstShow = first_show;
		if (urgent)
		{
			worker->mUrgent = true;
		}
		if (avatar_wear)
		{
			worker->mAvatarWear = true;
		}
		if (interface_image)
		{
			worker->mInterface = true;
		}
		worker->setDesiredDiscard(desired_discard, desired_size);
		worker->setCanUseHTTP(can_use_http) ;
		if (!worker->haveWork())
		{
			worker->setState(LLTextureFetchWorker::INIT);
			worker->unlockWorkMutex();
			worker->addWork(0, worker->runnablePriority());
		}
		else
		{
			worker->unlockWorkMutex();
		}
	}
	else
	{
		worker = new LLTextureFetchWorker(this, f_type, url, id, host, priority, desired_discard, desired_size, screen_px, first_show, urgent, interface_image, avatar_wear);
		lockQueue() ;
		mRequestMap[id] = worker;
		unlockQueue() ;
		worker->lockWorkMutex();
		worker->mActiveCount++;
		worker->mNeedsAux = needs_aux;
		worker->setCanUseHTTP(can_use_http) ;
		worker->unlockWorkMutex();
	}
 	LL_DEBUGS(LOG_TXT) << "REQUESTED: " << id << " f_type " << fttype_to_string(f_type)
					   << " Discard: " << desired_discard << " size " << desired_size << LL_ENDL;
	return true;
}
void LLTextureFetch::addToNetworkQueue(LLTextureFetchWorker* worker)
{
	lockQueue();
	bool in_request_map = (mRequestMap.find(worker->mID) != mRequestMap.end());
	unlockQueue();
	LLMutexLock lock(&mNetworkQueueMutex);
	if (in_request_map)
	{
		mNetworkQueue.insert(worker->mID);
	}
	for (cancel_queue_t::iterator iter1 = mCancelQueue.begin();
		 iter1 != mCancelQueue.end(); ++iter1)
	{
		iter1->second.erase(worker->mID);
	}
}
void LLTextureFetch::removeFromNetworkQueue(LLTextureFetchWorker* worker, bool cancel)
{
	LLMutexLock lock(&mNetworkQueueMutex);
	size_t erased = mNetworkQueue.erase(worker->mID);
	if (cancel && erased > 0)
	{
		mCancelQueue[worker->mHost].insert(worker->mID);
	}
}
void LLTextureFetch::noteHttpWait(U32& posted, bool& active, U32 rank)
{
	lockQueue();
	if (active)
	{
		std::multiset<U32>::iterator it = mHttpWaitRanks.find(posted);
		if (it != mHttpWaitRanks.end())
		{
			mHttpWaitRanks.erase(it);
		}
	}
	else
	{
		mHttpSendWaiting += 1;
	}
	mHttpWaitRanks.insert(rank);
	posted = rank;
	active = true;
	U32 best = mHttpWaitRanks.empty() ? 0 : *mHttpWaitRanks.rbegin();
	AllynAssetRank::textureWaitRank() = best;
	unlockQueue();
}
void LLTextureFetch::clearHttpWait(U32 posted, bool& active)
{
	if (!active)
	{
		return;
	}
	lockQueue();
	std::multiset<U32>::iterator it = mHttpWaitRanks.find(posted);
	if (it != mHttpWaitRanks.end())
	{
		mHttpWaitRanks.erase(it);
	}
	active = false;
	if ((S32)mHttpSendWaiting > 0)
	{
		mHttpSendWaiting -= 1;
	}
	U32 best = mHttpWaitRanks.empty() ? 0 : *mHttpWaitRanks.rbegin();
	AllynAssetRank::textureWaitRank() = best;
	unlockQueue();
}
void LLTextureFetch::addToHTTPQueue(const LLUUID& id)
{
	LLMutexLock lock(&mNetworkQueueMutex);
	mHTTPTextureQueue.insert(id);
	mTotalHTTPRequests++;
}
void LLTextureFetch::removeFromHTTPQueue(const LLUUID& id, S32 received_size)
{
	LLMutexLock lock(&mNetworkQueueMutex);
	mHTTPTextureQueue.erase(id);
}
void LLTextureFetch::deleteRequest(const LLUUID& id, bool cancel)
{
	lockQueue() ;
	LLTextureFetchWorker* worker = getWorkerAfterLock(id);
	removeRequest(worker, cancel, false);
}
void LLTextureFetch::removeRequest(LLTextureFetchWorker* worker, bool cancel, bool bNeedsLock)
{
	if(!worker)
	{
		if(!bNeedsLock)
			unlockQueue() ;
		return;
	}
	if(bNeedsLock)
		lockQueue() ;
	size_t erased_1 = mRequestMap.erase(worker->mID);
	unlockQueue() ;
	llassert_always(erased_1 > 0) ;
	removeFromNetworkQueue(worker, cancel);
	llassert_always(!(worker->getFlags(LLWorkerClass::WCF_DELETE_REQUESTED))) ;
	worker->scheduleDelete();
}
void LLTextureFetch::deleteAllRequests()
{
	while(1)
	{
		lockQueue();
		if(mRequestMap.empty())
		{
			unlockQueue() ;
			break;
		}
		LLTextureFetchWorker* worker = mRequestMap.begin()->second;
		removeRequest(worker, true, false);
	}
}
S32 LLTextureFetch::getNumRequests()
{
	lockQueue() ;
	S32 size = (S32)mRequestMap.size();
	unlockQueue() ;
	return size ;
}
S32 LLTextureFetch::getNumHTTPRequests()
{
	mNetworkQueueMutex.lock();
	S32 size = (S32)mHTTPTextureQueue.size();
	mNetworkQueueMutex.unlock();
	return size;
}
S32 LLTextureFetch::textureHttpWater() const
{
	if ((S32)mHttpSendWaiting >= 100)
	{
		return TEXTURE_HTTP_COLD_WATER;
	}
	return TEXTURE_HTTP_HIGH_WATER;
}
bool LLTextureFetch::deferFinerFetch() const
{
	S32 slots = mDecodeSlots;
	if (slots < 1)
	{
		slots = 1;
	}
	return (S32)mFirstShowWaiting > slots || (S32)mFirstCompleteWaiting > slots;
}
bool LLTextureFetch::texturesNeedHttpRoom() const
{
	if ((S32)mHttpSendWaiting <= 0)
	{
		return false;
	}
	S32 http_inflight = const_cast<LLTextureFetch*>(this)->getNumHTTPRequests();
	return http_inflight < (textureHttpWater() / 2);
}
U32 LLTextureFetch::getTotalNumHTTPRequests()
{
	mNetworkQueueMutex.lock() ;
	U32 size = mTotalHTTPRequests ;
	mNetworkQueueMutex.unlock() ;
	return size ;
}
LLTextureFetchWorker* LLTextureFetch::getWorkerAfterLock(const LLUUID& id)
{
	LLTextureFetchWorker* res = NULL;
	map_t::iterator iter = mRequestMap.find(id);
	if (iter != mRequestMap.end())
	{
		res = iter->second;
	}
	return res;
}
LLTextureFetchWorker* LLTextureFetch::getWorker(const LLUUID& id)
{
	LLMutexLock lock(&mQueueMutex) ;
	return getWorkerAfterLock(id) ;
}
bool LLTextureFetch::getRequestFinished(const LLUUID& id, S32& discard_level,
										LLPointer<LLImageRaw>& raw, LLPointer<LLImageRaw>& aux, S32& worker_state)
{
	bool res = false;
	LLTextureFetchWorker* worker = getWorker(id);
	if (worker)
	{
		worker_state = worker->mState;
		if (worker->wasAborted())
		{
			res = true;
		}
		else if (!worker->haveWork())
		{
			if (!mDebugPause)
			{
				worker->addWork(0, worker->runnablePriority());
			}
		}
		else if (worker->checkWork())
		{
			worker->lockWorkMutex();
			discard_level = worker->mDecodedDiscard;
			raw = worker->mRawImage;
			aux = worker->mAuxImage;
			F32 cache_read_time = worker->mCacheReadTime;
			if (cache_read_time != 0.f)
			{
				sCacheReadLatency.addValue(cache_read_time * 1000.f);
			}
			res = true;
			LL_DEBUGS("Texture") << id << ": Request Finished. State: " << worker->mState << " Discard: " << discard_level << LL_ENDL;
			worker->unlockWorkMutex();
		}
		else
		{
			worker->lockWorkMutex();
			if ((worker->mDecodedDiscard >= 0) &&
				(worker->mDecodedDiscard < discard_level || discard_level < 0) &&
				worker->mRawImage.notNull())
			{
				discard_level = worker->mDecodedDiscard;
				raw = worker->mRawImage;
				aux = worker->mAuxImage;
			}
			worker->unlockWorkMutex();
		}
	}
	else
	{
		worker_state = 0;
		res = true;
	}
	return res;
}
bool LLTextureFetch::getRequestCannotRefine(const LLUUID& id)
{
	bool res = false;
	LLTextureFetchWorker* worker = getWorker(id);
	if (worker)
	{
		worker->lockWorkMutex();
		res = worker->mCannotRefine;
		worker->unlockWorkMutex();
	}
	return res;
}
bool LLTextureFetch::updateRequestPriority(const LLUUID& id, F32 priority)
{
	bool res = false;
	LLTextureFetchWorker* worker = getWorker(id);
	if (worker)
	{
		worker->lockWorkMutex();
		worker->setImagePriority(priority);
		worker->unlockWorkMutex();
		res = true;
	}
	return res;
}
void LLTextureFetch::updateRequestScreen(const LLUUID& id, F32 screen_px, F32 priority_distance)
{
	LLTextureFetchWorker* worker = getWorker(id);
	if (!worker)
	{
		return;
	}
	worker->lockWorkMutex();
	worker->mScreenPixels = screen_px;
	worker->mPriorityDistance = priority_distance;
	worker->unlockWorkMutex();
}
void LLTextureFetch::markRequestUrgent(const LLUUID& id)
{
	LLTextureFetchWorker* worker = getWorker(id);
	if (worker)
	{
		worker->lockWorkMutex();
		worker->mUrgent = true;
		worker->unlockWorkMutex();
	}
}
S32 LLTextureFetch::getPending()
{
	S32 res;
	lockData();
    {
        LLMutexLock lock(&mQueueMutex);
        res = mRequestQueue.size();
        res += mCommands.size();
    }
	unlockData();
	return res;
}
void LLTextureFetch::logLoadPulse()
{
	S32 bom = 0;
	S32 host = 0;
	S32 mapa = 0;
	S32 cena = 0;
	S32 cache = 0;
	S32 espera = 0;
	S32 voo = 0;
	S32 decode = 0;
	S32 udp = 0;
	S32 disco = 0;
	S32 outra = 0;
	S32 dec_roupa = 0;
	S32 dec_mundo = 0;
	S32 dec_first = 0;
	S32 dec_refine = 0;
	S32 dec_ativo = 0;
	S32 dec_vazio = 0;
	S32 roupa_foco = 0;
	S32 roupa_16 = 0;
	S32 roupa_dd = 0;
	S32 roupa_longe = 0;
	S32 roupa_sem = 0;
	S32 roupa_eu = 0;
	S32 roupa_corte = 0;
	F32 roupa_espera = 0.f;
	F32 draw = gAgentCamera.mDrawDistance;
	if (!(draw > 1.f))
	{
		draw = 64.f;
	}
	lockQueue();
	for (map_t::iterator it = mRequestMap.begin(); it != mRequestMap.end(); ++it)
	{
		LLTextureFetchWorker* worker = it->second;
		if (!worker)
		{
			continue;
		}
		S32 kind = 0;
		S32 stage = 0;
		worker->classifyLoad(kind, stage);
		if (kind == 1) ++bom;
		else if (kind == 2) ++host;
		else if (kind == 3) ++mapa;
		else ++cena;
		if (stage == 1) ++cache;
		else if (stage == 2) ++espera;
		else if (stage == 3) ++voo;
		else if (stage == 4)
		{
			++decode;
			if (worker->mAvatarWear)
			{
				++dec_roupa;
			}
			else
			{
				++dec_mundo;
			}
			if (worker->mDecodeActive)
			{
				++dec_ativo;
			}
			if (worker->mFormattedImage.isNull() || worker->mFormattedImage->getDataSize() <= 0)
			{
				++dec_vazio;
			}
			else if (worker->mFinestDecoded < 0)
			{
				++dec_first;
			}
			else
			{
				++dec_refine;
			}
		}
		else if (stage == 5) ++udp;
		else if (stage == 6) ++disco;
		else ++outra;
		if (worker->mWaitingWear)
		{
			F32 dist = worker->mPriorityDistance;
			bool zoom = dist >= 0.f && dist < 0.05f;
			bool first_image = worker->mFinestDecoded < 0;
			if (worker->mUrgent)
			{
				++roupa_eu;
			}
			if (dist < 0.f)
			{
				++roupa_sem;
			}
			else if (zoom)
			{
				++roupa_foco;
			}
			else if (dist < 16.f)
			{
				++roupa_16;
			}
			else if (dist <= draw)
			{
				++roupa_dd;
			}
			else
			{
				++roupa_longe;
			}
			if (worker->mInterface || (worker->mUrgent && first_image) || ((zoom || (dist >= 0.f && dist < 16.f)) && first_image))
			{
				++roupa_corte;
			}
			roupa_espera += worker->mRequestedTimer.getElapsedTimeF32();
		}
	}
	const S32 total = (S32)mRequestMap.size();
	unlockQueue();
	const S32 http = getNumHTTPRequests();
	S32 malha_aberta = 0;
	for (S32 lod = 0; lod < 4; ++lod)
	{
		malha_aberta += (S32)gMeshRepo.mLoadingMeshes[lod].size();
	}
	S32 avatares = 0;
	S32 malha_sem = 0;
	const S32 objetos = gObjectList.getNumObjects();
	for (S32 i = 0; i < objetos; ++i)
	{
		LLViewerObject* obj = gObjectList.getObject(i);
		if (!obj)
		{
			continue;
		}
		if (obj->isAvatar())
		{
			++avatares;
		}
		if (obj->getPCode() != LL_PCODE_VOLUME)
		{
			continue;
		}
		LLVOVolume* vol = (LLVOVolume*)obj;
		if (!vol->isMesh())
		{
			continue;
		}
		LLVolume* volume = vol->getVolume();
		if (!volume || !volume->isMeshAssetLoaded())
		{
			++malha_sem;
		}
	}
	LL_INFOS("AllynLoad") << "fila"
		<< " texturas=" << total
		<< " http=" << http << "/" << textureHttpWater()
		<< " bom=" << bom
		<< " host=" << host
		<< " mapa=" << mapa
		<< " cena=" << cena
		<< " cache=" << cache
		<< " espera=" << espera
		<< " http_esp=" << (S32)mHttpSendWaiting
		<< " http_bloq_mundo=" << (U32)mHttpBlockWorld
		<< " voo=" << voo
		<< " decode=" << decode
		<< " dec_roupa=" << dec_roupa
		<< " dec_mundo=" << dec_mundo
		<< " dec_first=" << dec_first
		<< " dec_refine=" << dec_refine
		<< " dec_ativo=" << dec_ativo
		<< " dec_vazio=" << dec_vazio
		<< " cede_dec=" << (U32)mYieldDecode
		<< " cede_vaga=" << (U32)mYieldSlot
		<< " cede_espera=" << (U32)mYieldWait
		<< " cede_full=" << (U32)mYieldFull
		<< " cede_fundo=" << (U32)mYieldLow
		<< " cede_rank=" << (U32)mYieldRank
		<< " decode_ini=" << (U32)mDecodeStarted
		<< " mesmo_nivel=" << (U32)mSameLevelSkip
		<< " udp=" << udp
		<< " disco=" << disco
		<< " outra=" << outra
		<< " mb=" << (F32)getHttpTextureBytes() / 1000000.f
		<< " ok=" << getHttpOkCount()
		<< " parcial=" << getHttpPartialCount()
		<< " proibido=" << getHttpForbiddenCount()
		<< " sumiu=" << getHttpNotFoundCount()
		<< " falha=" << getHttpOtherFailCount()
		<< " primeiro=" << (S32)mFirstShowWaiting
		<< " primeiro_completo=" << (S32)mFirstCompleteWaiting
		<< " primeiro_roupa=" << (S32)mWearFirstWaiting
		<< " roupa_foco=" << roupa_foco
		<< " roupa_16=" << roupa_16
		<< " roupa_dd=" << roupa_dd
		<< " roupa_longe=" << roupa_longe
		<< " roupa_sem=" << roupa_sem
		<< " roupa_eu=" << roupa_eu
		<< " roupa_corte=" << roupa_corte
		<< " roupa_espera_ms=" << (roupa_foco + roupa_16 + roupa_dd + roupa_longe + roupa_sem > 0 ? (U32)(roupa_espera * 1000.f / (F32)(roupa_foco + roupa_16 + roupa_dd + roupa_longe + roupa_sem)) : 0)
		<< " roupa_first_n=" << (U32)mWearFirstCount
		<< " roupa_first_med_ms=" << ((U32)mWearFirstCount > 0 ? (U32)mWearFirstMsSum / (U32)mWearFirstCount : 0)
		<< " roupa_first_b0=" << (U32)mWearFirstBucket0
		<< " roupa_first_b1=" << (U32)mWearFirstBucket1
		<< " roupa_first_b2=" << (U32)mWearFirstBucket2
		<< " roupa_first_b3=" << (U32)mWearFirstBucket3
		<< " completo_n=" << (U32)mFirstCompleteStarted
		<< " completo_ok=" << (U32)mFirstCompleteDecoded
		<< " refine_n=" << (U32)mRefineStarted
		<< " refine_ok=" << (U32)mRefineDecoded
		<< " refine_full=" << (U32)mRefineFull
		<< " refine_cede=" << (U32)mRefineYield
		<< " refine_com_first=" << (U32)mRefineWhileFirst
		<< " refine_com_completo=" << (U32)mRefineWhileComplete
		<< " refine_wear_while_world_first=" << (U32)mRefineWearWhileWorldFirst
		<< " starve_skip=" << (U32)mRefineStarveSkip
		<< " starve_promove=" << (U32)mStarvationPromote
		<< " decodes=" << (S32)mDecodesInFlight
		<< " promove_eu=" << (U32)mWakeDecodeSelf
		<< " promove_roupa=" << (U32)mWakeDecodeWear
		<< " promove_mundo=" << (U32)mWakeDecodeWorld
		<< " malha_http=" << LLMeshRepository::sHTTPRequestCount
		<< " malha_mb=" << (F32)LLMeshRepository::sBytesReceived / 1000000.f
		<< " malha_lod=" << LLMeshRepository::sLODPending
		<< " malha_proc=" << LLMeshRepository::sLODProcessing
		<< " malha_fila=" << (S32)gMeshRepo.mPendingRequests.size()
		<< " pele_fila=" << (S32)gMeshRepo.mPendingSkinRequests.size()
		<< " malha_aberta=" << malha_aberta
		<< " pele_erro=" << LLMeshRepository::sSkinParseErrors
		<< " pele_pedida=" << LLMeshRepository::sSkinSent
		<< " cedeu=" << LLMeshRepository::sYieldToTexture
		<< " rank_tex=" << (U32)AllynAssetRank::textureWaitRank()
		<< " rank_malha=" << (U32)AllynAssetRank::meshWaitRank()
		<< " rank_porta=" << (U32)AllynAssetRank::meshGateRank()
		<< " avatares=" << avatares
		<< " objetos=" << objetos
		<< " malha_sem=" << malha_sem
		<< " cache_uso=" << (U32)mCacheServed
		<< " cache_parcial=" << (U32)mCachePartial
		<< " cache_miss=" << (U32)mCacheMiss
		<< " cache_pulou=" << (U32)mCacheSkipped
		<< " grava_ok=" << (U32)mCacheWriteOk
		<< " grava_falha=" << (U32)mCacheWriteFail
		<< " leitura_erro=" << LLTextureCache::sReadErrors
		<< " gravacao_erro=" << LLTextureCache::sWriteErrors
		<< " rapido_uso=" << LLTextureCache::sFastHits
		<< " rapido_vazio=" << LLTextureCache::sFastMisses
		<< " rapido_ruim=" << LLTextureCache::sFastBad
		<< " aceita=" << (U32)mViewerAccept
		<< " gpu=" << (U32)mGpuReplace
		<< " gpu_ok=" << (U32)mGpuOk
		<< " gpu_falha=" << (U32)mGpuFail
		<< " gpu_pula=" << (U32)mGpuSkip
		<< " gpu_fila=" << (S32)gTextureList.mCreateTextureList.size()
		<< " cede_aprov=" << (U32)mYieldApprove
		<< (espera > 0 && http >= 24 ? " teto" : "")
		<< (udp > 0 ? " udp_aberto" : "")
		<< LL_ENDL;
	const U32 gpu_fila = (U32)gTextureList.mCreateTextureList.size();
	if (gpu_fila >= 50u || (U32)mGpuFail > 0)
	{
		LL_INFOS("AllynGpu") << "upload fila=" << gpu_fila
			<< " ok=" << (U32)mGpuOk
			<< " falha=" << (U32)mGpuFail
			<< " pula=" << (U32)mGpuSkip
			<< " tentativa=" << (U32)mGpuReplace
			<< " aceita=" << (U32)mViewerAccept
			<< " decode_estado=" << decode
			<< " decodes=" << (S32)mDecodesInFlight
			<< LL_ENDL;
	}
}
bool LLTextureFetch::runCondition()
{
	bool have_no_commands(false);
	{
		LLMutexLock lock(&mQueueMutex);
		have_no_commands = mCommands.empty();
	}
	return ! (have_no_commands
			  && (mRequestQueue.empty() && mIdleThread));
}
void LLTextureFetch::commonUpdate()
{
	cmdDoWork();
}
S32 LLTextureFetch::update(F32 max_time_ms)
{
	S32 res = LLWorkerThread::update(max_time_ms);
	if (!mDebugPause)
	{
		if (LLStartUp::getStartupState() > STATE_AGENT_SEND)
		{
			sendRequestListToSimulators();
		}
	}
	if (!mThreaded)
	{
		commonUpdate();
	}
	return res;
}
void LLTextureFetch::shutDownTextureCacheThread()
{
	if(mTextureCache)
	{
		llassert_always(mTextureCache->isQuitting() || mTextureCache->isStopped()) ;
		mTextureCache = NULL ;
	}
}
void LLTextureFetch::shutDownImageDecodeThread()
{
	if(mImageDecodeThread)
	{
		llassert_always(mImageDecodeThread->isQuitting() || mImageDecodeThread->isStopped()) ;
		mImageDecodeThread = NULL ;
	}
}
void LLTextureFetch::startThread()
{
}
void LLTextureFetch::endThread()
{
	LL_INFOS(LOG_TXT) << "CacheReads:  " << mTotalCacheReadCount
					  << ", CacheWrites:  " << mTotalCacheWriteCount
					  << ", TotalHTTPReq:  " << getTotalNumHTTPRequests()
					  << ", HTTP ok/206/403/404/other/mapfail: "
					  << (U32)mHttpOkCount << "/" << (U32)mHttpPartialCount << "/"
					  << (U32)mHttpForbiddenCount << "/" << (U32)mHttpNotFoundCount << "/"
					  << (U32)mHttpOtherFailCount << "/" << (U32)mHttpMapFailCount
					  << LL_ENDL;
}
void LLTextureFetch::recordHttpResult(S32 status, bool is_map_tile, S32 received_bytes)
{
	if (status == HTTP_OK)
	{
		mHttpOkCount++;
		if (received_bytes > 0 && !is_map_tile)
		{
			mHttpTextureBytes += (U32)received_bytes;
		}
		return;
	}
	if (status == HTTP_PARTIAL_CONTENT)
	{
		mHttpPartialCount++;
		if (received_bytes > 0 && !is_map_tile)
		{
			mHttpTextureBytes += (U32)received_bytes;
		}
		return;
	}
	if (is_map_tile)
	{
		mHttpMapFailCount++;
		return;
	}
	if (status == HTTP_FORBIDDEN)
	{
		mHttpForbiddenCount++;
		return;
	}
	if (status == HTTP_NOT_FOUND)
	{
		mHttpNotFoundCount++;
		return;
	}
	mHttpOtherFailCount++;
}
void LLTextureFetch::serviceWaits()
{
	const S32 kCap = 8;
	LLTextureFetchWorker* http_workers[8];
	U32 http_ranks[8];
	S32 http_count = 0;
	LLTextureFetchWorker* ready_workers[8];
	S32 ready_count = 0;
	LLTextureFetchWorker* decode_workers[8];
	U32 decode_scores[8];
	bool decode_guard[8];
	S32 decode_count = 0;
	LLTextureFetchWorker* starve_worker = NULL;
	F32 starve_wait = FETCH_UNPLACED_WAIT;
	bool blocked_refine = false;
	bool promoted_refine = false;
	S32 decode_room = mDecodeSlots - (S32)mDecodesInFlight;
	S32 http_cap = textureHttpWater() - getNumHTTPRequests();
	if (decode_room > kCap)
	{
		decode_room = kCap;
	}
	if (decode_room < 0)
	{
		decode_room = 0;
	}
	lockQueue();
	for (map_t::iterator it = mRequestMap.begin(); it != mRequestMap.end(); ++it)
	{
		LLTextureFetchWorker* worker = it->second;
		if (!worker)
		{
			continue;
		}
		U32 pri = worker->getPriority();
		const bool decode_parked = worker->mState == LLTextureFetchWorker::DECODE_IMAGE && !worker->mDecodeActive;
		if (pri >= LLWorkerThread::PRIORITY_HIGH && !decode_parked)
		{
			continue;
		}
		if ((worker->mState == LLTextureFetchWorker::WAIT_HTTP_REQ && worker->mLoaded)
			|| (worker->mState == LLTextureFetchWorker::DECODE_IMAGE_UPDATE && worker->mDecoded))
		{
			if (ready_count < kCap)
			{
				ready_workers[ready_count] = worker;
				++ready_count;
			}
			continue;
		}
		if (worker->mState == LLTextureFetchWorker::SEND_HTTP_REQ
			&& (worker->mUrgent || http_cap > 0))
		{
			bool avatar_bake = worker->mFTType == FTT_SERVER_BAKE || worker->mFTType == FTT_HOST_BAKE;
			U32 rank = worker->mInterface ? (U32)AllynAssetRank::URGENT + 1u : (worker->mUrgent ? (U32)AllynAssetRank::URGENT : AllynAssetRank::fetchRank(worker->mScreenPixels, worker->mFinestDecoded >= 0, avatar_bake, worker->mPriorityDistance, gAgentCamera.mDrawDistance));
			S32 room = http_cap;
			if (room < 1)
			{
				room = 1;
			}
			if (room > kCap)
			{
				room = kCap;
			}
			S32 slot = http_count;
			if (slot > room)
			{
				slot = room;
			}
			while (slot > 0 && http_ranks[slot - 1] < rank)
			{
				if (slot < room)
				{
					http_ranks[slot] = http_ranks[slot - 1];
					http_workers[slot] = http_workers[slot - 1];
				}
				--slot;
			}
			if (slot < room)
			{
				http_ranks[slot] = rank;
				http_workers[slot] = worker;
				if (http_count < room)
				{
					++http_count;
				}
			}
			continue;
		}
		if (decode_room > 0 && worker->mState == LLTextureFetchWorker::DECODE_IMAGE)
		{
			if (worker->mDesiredDiscard < 0 || worker->mFormattedImage.isNull() || worker->mFormattedImage->getDataSize() <= 0)
			{
				continue;
			}
			bool unseen = worker->mFinestDecoded < 0;
			bool j2c = worker->mFormattedImage->getCodec() == IMG_CODEC_J2C;
			bool have_all = worker->mHaveAllData != FALSE;
			S32 discard = discardForDecode(have_all, j2c, worker->mLoadedDiscard, worker->mDesiredDiscard);
			if (j2c && unseen)
			{
				F32 extent = firstDecodeExtent(worker->mAvatarWear);
				discard = coarseDiscard(worker->mFormattedImage->getWidth(), worker->mFormattedImage->getHeight(), discard, extent);
			}
			if (discard < 0)
			{
				continue;
			}
			DecodeStage stage = classifyDecodeStage(unseen, have_all, discard, worker->mFinestDecoded);
			if (stage == DECODE_STAGE_NONE)
			{
				continue;
			}
			bool refine = stage == DECODE_STAGE_REFINE;
			bool early_waiting = (S32)mFirstShowWaiting > 0 || (S32)mFirstCompleteWaiting > 0;
			bool allow_starve = (U32)mRefineStarveSkip >= REFINE_STARVE_PROMOTE_AFTER;
			bool placed = worker->mPriorityDistance >= 0.f || worker->mAvatarWear;
			if (refine && !placed && early_waiting && !allow_starve)
			{
				blocked_refine = true;
			}
			F32 waited = worker->mRequestedTimer.getElapsedTimeF32();
			F32 pxf = worker->mScreenPixels;
			if (!worker->mUrgent && !worker->mInterface && pxf < 1.f && worker->mPriorityDistance < 0.f && waited < FETCH_UNPLACED_WAIT)
			{
				continue;
			}
			if (waited >= starve_wait && !worker->mUrgent && !worker->mInterface)
			{
				starve_wait = waited;
				starve_worker = worker;
			}
			if (pxf < 0.f)
			{
				pxf = 0.f;
			}
			if (pxf > 1000000.f)
			{
				pxf = 1000000.f;
			}
			U32 px = (U32)pxf;
			bool zoom = worker->mPriorityDistance >= 0.f && worker->mPriorityDistance < 0.05f;
			bool first = stage == DECODE_STAGE_FIRST || stage == DECODE_STAGE_FIRST_COMPLETE;
			bool full_refine = refine && discard <= 0;
			U32 score;
			if (worker->mInterface)
			{
				score = 0xC0000000u + px;
			}
			else
			{
				score = AllynAssetRank::decodeScore(pxf, first, worker->mAvatarWear, worker->mUrgent, zoom, full_refine, worker->mPriorityDistance, gAgentCamera.mDrawDistance, waited);
			}
			bool near_wear = worker->mAvatarWear && worker->mPriorityDistance >= 0.f && worker->mPriorityDistance < 16.f;
			bool guard = worker->mInterface || (worker->mUrgent && first) || ((zoom || near_wear) && first);
			S32 slot = decode_count;
			if (slot > decode_room)
			{
				slot = decode_room;
			}
			while (slot > 0 && decode_scores[slot - 1] < score)
			{
				if (slot < decode_room)
				{
					decode_scores[slot] = decode_scores[slot - 1];
					decode_workers[slot] = decode_workers[slot - 1];
					decode_guard[slot] = decode_guard[slot - 1];
				}
				--slot;
			}
			if (slot < decode_room)
			{
				decode_scores[slot] = score;
				decode_workers[slot] = worker;
				decode_guard[slot] = guard;
				if (decode_count < decode_room)
				{
					++decode_count;
				}
			}
		}
	}
	if (starve_worker && decode_room > 0)
	{
		bool already = false;
		for (S32 i = 0; i < decode_count; ++i)
		{
			if (decode_workers[i] == starve_worker)
			{
				already = true;
				break;
			}
		}
		if (!already)
		{
			if (decode_room == 1 && decode_count == 1 && !decode_guard[0])
			{
				static U32 starve_turn = 0;
				++starve_turn;
				if ((starve_turn % 4u) == 0u)
				{
					decode_workers[0] = starve_worker;
				}
			}
			else if (decode_count < decode_room)
			{
				decode_workers[decode_count] = starve_worker;
				++decode_count;
			}
			else
			{
				S32 victim = -1;
				for (S32 i = decode_count - 1; i >= 0; --i)
				{
					if (!decode_guard[i])
					{
						victim = i;
						break;
					}
				}
				if (victim >= 0)
				{
					decode_workers[victim] = starve_worker;
				}
			}
		}
	}
	unlockQueue();
	for (S32 i = 0; i < ready_count; ++i)
	{
		ready_workers[i]->setPriority(ready_workers[i]->runnablePriority());
		mWakeHttp += 1;
	}
	for (S32 i = 0; i < http_count; ++i)
	{
		http_workers[i]->setPriority(http_workers[i]->runnablePriority());
		mWakeHttp += 1;
	}
	for (S32 i = 0; i < decode_count; ++i)
	{
		LLTextureFetchWorker* promoted = decode_workers[i];
		promoted->diagDecode(LLTextureFetchWorker::DIAG_PROMOTE, "DECODE_PROMOTE", promoted->mLoadedDiscard, -1, 0.f);
		promoted->setPriority(LLWorkerThread::PRIORITY_HIGH | promoted->mWorkPriority);
		mWakeDecode += 1;
		if (promoted->mFinestDecoded >= 0 && promoted->mHaveAllData)
		{
			promoted_refine = true;
		}
		if (promoted->mInterface || promoted->mUrgent)
		{
			mWakeDecodeSelf += 1;
		}
		else if (promoted->mAvatarWear)
		{
			mWakeDecodeWear += 1;
		}
		else
		{
			mWakeDecodeWorld += 1;
		}
	}
	bool early_waiting = (S32)mFirstShowWaiting > 0 || (S32)mFirstCompleteWaiting > 0;
	if (promoted_refine && early_waiting)
	{
		mRefineStarveSkip = 0;
	}
	else if (blocked_refine)
	{
		mRefineStarveSkip += 1;
	}
	else if (!early_waiting)
	{
		mRefineStarveSkip = 0;
	}
}
void LLTextureFetch::threadedUpdate()
{
	const F32 PROCESS_TIME = 0.05f;
	static LLFrameTimer process_timer;
	if (process_timer.getElapsedTimeF32() >= PROCESS_TIME)
	{
		process_timer.reset();
		commonUpdate();
	}
	static LLTimer wake_timer;
	if (wake_timer.getElapsedTimeF32() >= 0.02f)
	{
		wake_timer.reset();
		serviceWaits();
		S32 ran = 0;
		while (ran < 24)
		{
			U32 pri = 0;
			LLQueuedThread::handle_t head = LLQueuedThread::nullHandle();
			lockData();
			if (!mRequestQueue.empty())
			{
				LLQueuedThread::QueuedRequest* req = *mRequestQueue.begin();
				pri = req->getPriority();
				head = req->getHashKey();
			}
			unlockData();
			if (head == LLQueuedThread::nullHandle() || pri < LLWorkerThread::PRIORITY_HIGH)
			{
				break;
			}
			processNextRequest();
			++ran;
			bool stuck = false;
			lockData();
			if (!mRequestQueue.empty())
			{
				LLQueuedThread::QueuedRequest* again = *mRequestQueue.begin();
				stuck = again->getHashKey() == head && again->getPriority() >= LLWorkerThread::PRIORITY_HIGH;
			}
			unlockData();
			if (stuck)
			{
				break;
			}
		}
	}
#if 0
	const F32 INFO_TIME = 1.0f;
	static LLFrameTimer info_timer;
	if (info_timer.getElapsedTimeF32() >= INFO_TIME)
	{
		S32 q = mCurlGetRequest->getQueued();
		if (q > 0)
		{
			LL_INFOS(LOG_TXT) << "Queued gets: " << q << LL_ENDL;
			info_timer.reset();
		}
	}
#endif
}
void LLTextureFetch::sendRequestListToSimulators()
{
	const F32 REQUEST_DELTA_TIME = 0.10f;
	const S32 IMAGES_PER_REQUEST = 50;
	const F32 SIM_LAZY_FLUSH_TIMEOUT = 10.0f;
	const F32 MIN_REQUEST_TIME = 1.0f;
	const F32 MIN_DELTA_PRIORITY = 1000.f;
	static LLFrameTimer timer;
	if (timer.getElapsedTimeF32() < REQUEST_DELTA_TIME)
	{
		return;
	}
	timer.reset();
	typedef std::set<LLTextureFetchWorker*,LLTextureFetchWorker::Compare> request_list_t;
	typedef std::map< LLHost, request_list_t > work_request_map_t;
	work_request_map_t requests;
	{
	LLMutexLock lock2(&mNetworkQueueMutex);
	for (queue_t::iterator iter = mNetworkQueue.begin(); iter != mNetworkQueue.end(); )
	{
		queue_t::iterator curiter = iter++;
		LLTextureFetchWorker* req = getWorker(*curiter);
		if (!req)
		{
			mNetworkQueue.erase(curiter);
			continue;
		}
		if ((req->mState != LLTextureFetchWorker::SEND_UDP_REQ) &&
			(req->mState != LLTextureFetchWorker::WAIT_UDP_REQ) &&
			(req->mState != LLTextureFetchWorker::LOAD_FROM_SIMULATOR))
		{
				LL_WARNS(LOG_TXT) << "Worker: " << req->mID << " in mNetworkQueue but in wrong state: " << req->mState << LL_ENDL;
			mNetworkQueue.erase(curiter);
			continue;
		}
		if (req->mID == mDebugID)
		{
			mDebugCount++;
		}
		if (req->mSentRequest == LLTextureFetchWorker::SENT_SIM &&
			req->mTotalPackets > 0 &&
			req->mLastPacket >= req->mTotalPackets-1)
		{
			continue;
		}
		F32 elapsed = req->mRequestedTimer.getElapsedTimeF32();
		{
			F32 delta_priority = llabs(req->mRequestedPriority - req->mImagePriority);
			if ((req->mSimRequestedDiscard != req->mDesiredDiscard) ||
				(delta_priority > MIN_DELTA_PRIORITY && elapsed >= MIN_REQUEST_TIME) ||
				(elapsed >= SIM_LAZY_FLUSH_TIMEOUT))
			{
				requests[req->mHost].insert(req);
			}
		}
	}
	}
	for (work_request_map_t::iterator iter1 = requests.begin();
		 iter1 != requests.end(); ++iter1)
	{
		LLHost host = iter1->first;
		if (host == LLHost::invalid)
		{
			host = gAgent.getRegionHost();
		}
		S32 sim_request_count = 0;
		for (request_list_t::iterator iter2 = iter1->second.begin();
			 iter2 != iter1->second.end(); ++iter2)
		{
			LLTextureFetchWorker* req = *iter2;
			if (gMessageSystem)
			{
				if (req->mSentRequest != LLTextureFetchWorker::SENT_SIM)
				{
					req->lockWorkMutex();
					req->setupPacketData();
					req->unlockWorkMutex();
				}
				if (0 == sim_request_count)
				{
					gMessageSystem->newMessageFast(_PREHASH_RequestImage);
					gMessageSystem->nextBlockFast(_PREHASH_AgentData);
					gMessageSystem->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
					gMessageSystem->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
				}
				S32 packet = req->mLastPacket + 1;
				gMessageSystem->nextBlockFast(_PREHASH_RequestImage);
				gMessageSystem->addUUIDFast(_PREHASH_Image, req->mID);
				gMessageSystem->addS8Fast(_PREHASH_DiscardLevel, (S8)req->mDesiredDiscard);
				gMessageSystem->addF32Fast(_PREHASH_DownloadPriority, req->mImagePriority);
				gMessageSystem->addU32Fast(_PREHASH_Packet, packet);
				gMessageSystem->addU8Fast(_PREHASH_Type, req->mType);
				static LLCachedControl<bool> log_to_viewer_log(gSavedSettings,"LogTextureDownloadsToViewerLog");
				static LLCachedControl<bool> log_to_sim(gSavedSettings,"LogTextureDownloadsToSimulator");
				if (log_to_viewer_log || log_to_sim)
				{
					mTextureInfo.setRequestStartTime(req->mID, LLTimer::getTotalTime());
					mTextureInfo.setRequestOffset(req->mID, 0);
					mTextureInfo.setRequestSize(req->mID, 0);
					mTextureInfo.setRequestType(req->mID, LLTextureInfoDetails::REQUEST_TYPE_UDP);
				}
				req->lockWorkMutex();
				req->mSentRequest = LLTextureFetchWorker::SENT_SIM;
				req->mSimRequestedDiscard = req->mDesiredDiscard;
				req->mRequestedPriority = req->mImagePriority;
				req->mRequestedTimer.reset();
				req->unlockWorkMutex();
				sim_request_count++;
				if (sim_request_count >= IMAGES_PER_REQUEST)
				{
					gMessageSystem->sendSemiReliable(host, NULL, NULL);
					sim_request_count = 0;
				}
			}
		}
		if (gMessageSystem && sim_request_count > 0 && sim_request_count < IMAGES_PER_REQUEST)
		{
			gMessageSystem->sendSemiReliable(host, NULL, NULL);
			sim_request_count = 0;
		}
	}
	{
	LLMutexLock lock2(&mNetworkQueueMutex);
	if (gMessageSystem && !mCancelQueue.empty())
	{
		for (cancel_queue_t::iterator iter1 = mCancelQueue.begin();
			 iter1 != mCancelQueue.end(); ++iter1)
		{
			LLHost host = iter1->first;
			if (host == LLHost::invalid)
			{
				host = gAgent.getRegionHost();
			}
			S32 request_count = 0;
			for (queue_t::iterator iter2 = iter1->second.begin();
				 iter2 != iter1->second.end(); ++iter2)
			{
				if (0 == request_count)
				{
					gMessageSystem->newMessageFast(_PREHASH_RequestImage);
					gMessageSystem->nextBlockFast(_PREHASH_AgentData);
					gMessageSystem->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
					gMessageSystem->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
				}
				gMessageSystem->nextBlockFast(_PREHASH_RequestImage);
				gMessageSystem->addUUIDFast(_PREHASH_Image, *iter2);
				gMessageSystem->addS8Fast(_PREHASH_DiscardLevel, -1);
				gMessageSystem->addF32Fast(_PREHASH_DownloadPriority, 0);
				gMessageSystem->addU32Fast(_PREHASH_Packet, 0);
				gMessageSystem->addU8Fast(_PREHASH_Type, 0);
				request_count++;
				if (request_count >= IMAGES_PER_REQUEST)
				{
					gMessageSystem->sendSemiReliable(host, NULL, NULL);
					request_count = 0;
				}
			}
			if (request_count > 0 && request_count < IMAGES_PER_REQUEST)
			{
				gMessageSystem->sendSemiReliable(host, NULL, NULL);
			}
		}
		mCancelQueue.clear();
	}
	}
}
bool LLTextureFetchWorker::insertPacket(S32 index, U8* data, S32 size)
{
	mRequestedTimer.reset();
	if (index >= mTotalPackets)
	{
		return false;
	}
	if (index > 0 && index < mTotalPackets-1 && size != MAX_IMG_PACKET_SIZE)
	{
		return false;
	}
	if (index >= (S32)mPackets.size())
	{
		mPackets.resize(index+1, (PacketData*)NULL);
	}
	else if (mPackets[index] != NULL)
	{
		return false;
	}
	mPackets[index] = new PacketData(data, size);
	while (mLastPacket+1 < (S32)mPackets.size() && mPackets[mLastPacket+1] != NULL)
	{
		++mLastPacket;
	}
	return true;
}
void LLTextureFetchWorker::setState(e_state new_state)
{
	mState = new_state;
}
bool LLTextureFetch::receiveImageHeader(const LLHost& host, const LLUUID& id, U8 codec, U16 packets, U32 totalbytes,
										U16 data_size, U8* data)
{
	LLTextureFetchWorker* worker = getWorker(id);
	bool res = true;
	++mPacketCount;
	if (!worker)
	{
		res = false;
	}
	else if (worker->mState != LLTextureFetchWorker::WAIT_UDP_REQ ||
			 worker->mSentRequest != LLTextureFetchWorker::SENT_SIM)
	{
		res = false;
	}
	else if (worker->mLastPacket != -1)
	{
		res = false;
	}
	else if (!data_size)
	{
		res = false;
	}
	if (!res)
	{
		mNetworkQueueMutex.lock();
		++mBadPacketCount;
		mCancelQueue[host].insert(id);
		mNetworkQueueMutex.unlock();
		return false;
	}
	LLViewerStatsRecorder::instance().textureFetch(data_size);
	LLViewerStatsRecorder::instance().log(0.1f);
	worker->lockWorkMutex();
	worker->mImageCodec = codec;
	worker->mTotalPackets = packets;
	worker->mFileSize = (S32)totalbytes;
	llassert_always(totalbytes > 0);
	llassert_always(data_size == FIRST_PACKET_SIZE || data_size == worker->mFileSize);
	res = worker->insertPacket(0, data, data_size);
	worker->setPriority(worker->runnablePriority());
	worker->setState(LLTextureFetchWorker::LOAD_FROM_SIMULATOR);
	worker->unlockWorkMutex();
	return res;
}
bool LLTextureFetch::receiveImagePacket(const LLHost& host, const LLUUID& id, U16 packet_num, U16 data_size, U8* data)
{
	LLTextureFetchWorker* worker = getWorker(id);
	bool res = true;
	++mPacketCount;
	if (!worker)
	{
		res = false;
	}
	else if (worker->mLastPacket == -1)
	{
		res = false;
	}
	else if (!data_size)
	{
		res = false;
	}
	if (!res)
	{
		mNetworkQueueMutex.lock();
		++mBadPacketCount;
		mCancelQueue[host].insert(id);
		mNetworkQueueMutex.unlock();
		return false;
	}
	LLViewerStatsRecorder::instance().textureFetch(data_size);
	LLViewerStatsRecorder::instance().log(0.1f);
	worker->lockWorkMutex();
	res = worker->insertPacket(packet_num, data, data_size);
	if ((worker->mState == LLTextureFetchWorker::LOAD_FROM_SIMULATOR) ||
		(worker->mState == LLTextureFetchWorker::WAIT_UDP_REQ))
	{
		worker->setPriority(worker->runnablePriority());
		worker->setState(LLTextureFetchWorker::LOAD_FROM_SIMULATOR);
	}
	else
	{
		removeFromNetworkQueue(worker, true);
	}
	if(packet_num >= (worker->mTotalPackets - 1))
	{
		static LLCachedControl<bool> log_to_viewer_log(gSavedSettings,"LogTextureDownloadsToViewerLog");
		static LLCachedControl<bool> log_to_sim(gSavedSettings,"LogTextureDownloadsToSimulator");
		if (log_to_viewer_log || log_to_sim)
		{
			U64Microseconds timeNow = LLTimer::getTotalTime();
			mTextureInfo.setRequestSize(id, worker->mFileSize);
			mTextureInfo.setRequestCompleteTimeAndLog(id, timeNow);
		}
	}
	worker->unlockWorkMutex();
	return res;
}
BOOL LLTextureFetch::isFromLocalCache(const LLUUID& id)
{
	BOOL from_cache = FALSE;
	LLTextureFetchWorker* worker = getWorker(id);
	if (worker)
	{
		worker->lockWorkMutex();
		from_cache = worker->mInLocalCache;
		worker->unlockWorkMutex();
	}
	return from_cache;
}
S32 LLTextureFetch::getFetchState(const LLUUID& id, F32& data_progress_p, F32& requested_priority_p,
								  U32& fetch_priority_p, F32& fetch_dtime_p, F32& request_dtime_p, bool& can_use_http)
{
	S32 state = LLTextureFetchWorker::INVALID;
	F32 data_progress = 0.0f;
	F32 requested_priority = 0.0f;
	F32 fetch_dtime = 999999.f;
	F32 request_dtime = 999999.f;
	U32 fetch_priority = 0;
	LLTextureFetchWorker* worker = getWorker(id);
	if (worker && worker->haveWork())
	{
		worker->lockWorkMutex();
		state = worker->mState;
		fetch_dtime = worker->mFetchTimer.getElapsedTimeF32();
		request_dtime = worker->mRequestedTimer.getElapsedTimeF32();
		if (worker->mFileSize > 0)
		{
			if (state == LLTextureFetchWorker::LOAD_FROM_SIMULATOR)
			{
				S32 data_size = FIRST_PACKET_SIZE + (worker->mLastPacket-1) * MAX_IMG_PACKET_SIZE;
				data_size = llmax(data_size, 0);
				data_progress = (F32)data_size / (F32)worker->mFileSize;
			}
			else if (worker->mFormattedImage.notNull())
			{
				data_progress = (F32)worker->mFormattedImage->getDataSize() / (F32)worker->mFileSize;
			}
		}
		if (state >= LLTextureFetchWorker::LOAD_FROM_NETWORK && state <= LLTextureFetchWorker::WAIT_HTTP_REQ)
		{
			requested_priority = worker->mRequestedPriority;
		}
		else
		{
			requested_priority = worker->mImagePriority;
		}
		fetch_priority = worker->getPriority();
		can_use_http = worker->getCanUseHTTP() ;
		worker->unlockWorkMutex();
	}
	data_progress_p = data_progress;
	requested_priority_p = requested_priority;
	fetch_priority_p = fetch_priority;
	fetch_dtime_p = fetch_dtime;
	request_dtime_p = request_dtime;
	return state;
}
void LLTextureFetch::dump()
{
	LL_INFOS(LOG_TXT) << "LLTextureFetch REQUESTS:" << LL_ENDL;
	for (request_queue_t::iterator iter = mRequestQueue.begin();
		 iter != mRequestQueue.end(); ++iter)
	{
		LLQueuedThread::QueuedRequest* qreq = *iter;
		LLWorkerThread::WorkRequest* wreq = (LLWorkerThread::WorkRequest*)qreq;
		LLTextureFetchWorker* worker = (LLTextureFetchWorker*)wreq->getWorkerClass();
		LL_INFOS(LOG_TXT) << " ID: " << worker->mID
				<< " PRI: " << llformat("0x%08x",wreq->getPriority())
				<< " STATE: " << worker->sStateDescs[worker->mState]
				<< LL_ENDL;
	}
	LL_INFOS(LOG_TXT) << "LLTextureFetch ACTIVE_HTTP:" << LL_ENDL;
	for (queue_t::const_iterator iter(mHTTPTextureQueue.begin());
		 mHTTPTextureQueue.end() != iter;
		 ++iter)
	{
		LL_INFOS(LOG_TXT) << " ID: " << (*iter) << LL_ENDL;
	}
}
void LLTextureFetch::updateStateStats(U32 cache_read, U32 cache_write)
{
	LLMutexLock lock(&mQueueMutex);
	mTotalCacheReadCount += cache_read;
	mTotalCacheWriteCount += cache_write;
}
void LLTextureFetch::getStateStats(U32 * cache_read, U32 * cache_write)
{
	U32 ret1(0U), ret2(0U);
	{
		LLMutexLock lock(&mQueueMutex);
		ret1 = mTotalCacheReadCount;
		ret2 = mTotalCacheWriteCount;
	}
	*cache_read = ret1;
	*cache_write = ret2;
}
void LLTextureFetch::commandSetRegion(U64 region_handle)
{
	TFReqSetRegion * req = new TFReqSetRegion(region_handle);
	cmdEnqueue(req);
}
void LLTextureFetch::commandSendMetrics(const std::string & caps_url,
										const LLUUID & session_id,
										const LLUUID & agent_id,
										LLViewerAssetStats * main_stats)
{
	TFReqSendMetrics * req = new TFReqSendMetrics(caps_url, session_id, agent_id, main_stats);
	cmdEnqueue(req);
}
void LLTextureFetch::commandDataBreak()
{
	LLTextureFetch::svMetricsDataBreak = true;
}
void LLTextureFetch::cmdEnqueue(TFRequest * req)
{
	lockQueue();
	mCommands.push_back(req);
	unlockQueue();
	unpause();
}
LLTextureFetch::TFRequest * LLTextureFetch::cmdDequeue()
{
	TFRequest * ret = 0;
	lockQueue();
	if (! mCommands.empty())
	{
		ret = mCommands.front();
		mCommands.pop_front();
	}
	unlockQueue();
	return ret;
}
void LLTextureFetch::cmdDoWork()
{
	if (mDebugPause)
	{
		return;
	}
	TFRequest * req = cmdDequeue();
	if (req)
	{
		req->doWork(this);
		delete req;
	}
}
namespace
{
class AssetReportHandler : public LLHTTPClient::ResponderWithCompleted
{
public:
	virtual void httpCompleted(void)
	{
		if (mStatus)
		{
			LL_DEBUGS("Texture") << "Successfully delivered asset metrics to grid."
								<< LL_ENDL;
		}
		else
		{
			LL_WARNS("Texture") << "Error delivering asset metrics to grid.  Reason:  "
								<< mStatus << LL_ENDL;
		}
	}
	AIHTTPTimeoutPolicy const& getHTTPTimeoutPolicy(void) const { return assetReportHandler_timeout; }
	char const* getName(void) const { return "AssetReportHandler"; }
};
bool
TFReqSetRegion::doWork(LLTextureFetch *)
{
	LLViewerAssetStatsFF::set_region_thread1(mRegionHandle);
	return true;
}
TFReqSendMetrics::~TFReqSendMetrics()
{
	delete mMainStats;
	mMainStats = 0;
}
bool
TFReqSendMetrics::doWork(LLTextureFetch * fetcher)
{
	if (! gViewerAssetStatsThread1)
		return true;
	static volatile bool reporting_started(false);
	static volatile S32 report_sequence(0);
	LLViewerAssetStats & main_stats = *mMainStats;
	main_stats.merge(*gViewerAssetStatsThread1);
	LLSD merged_llsd = main_stats.asLLSD(true);
	merged_llsd["session_id"] = mSessionID;
	merged_llsd["agent_id"] = mAgentID;
	merged_llsd["message"] = "ViewerAssetMetrics";
	merged_llsd["sequence"] = report_sequence;
	merged_llsd["initial"] = ! reporting_started;
	merged_llsd["break"] = LLTextureFetch::svMetricsDataBreak;
	if (S32_MAX == ++report_sequence)
		report_sequence = 0;
	reporting_started = true;
	merged_llsd["truncated"] = truncate_viewer_metrics(10, merged_llsd);
	if (! mCapsURL.empty())
	{
		if(fetcher->isQAMode() || true)
			LLHTTPClient::post(mCapsURL, merged_llsd, new AssetReportHandler());
		else
			LLHTTPClient::post(mCapsURL, merged_llsd, new LLHTTPClient::ResponderIgnore());
		LLTextureFetch::svMetricsDataBreak = false;
	}
	else
	{
		LLTextureFetch::svMetricsDataBreak = true;
	}
	if (fetcher->isQAMode())
	{
		LL_INFOS("Textures") << ll_pretty_print_sd(merged_llsd) << LL_ENDL;
	}
	gViewerAssetStatsThread1->reset();
	return true;
}
bool
truncate_viewer_metrics(int max_regions, LLSD & metrics)
{
	static const LLSD::String reg_tag("regions");
	static const LLSD::String duration_tag("duration");
	LLSD & reg_map(metrics[reg_tag]);
	if (reg_map.size() <= max_regions)
	{
		return false;
	}
	typedef std::multimap<LLSD::Real, int> reg_ordered_list_t;
	reg_ordered_list_t regions_by_duration;
	int ind(0);
	LLSD::array_const_iterator it_end(reg_map.endArray());
	for (LLSD::array_const_iterator it(reg_map.beginArray()); it_end != it; ++it, ++ind)
	{
		LLSD::Real duration = (*it)[duration_tag].asReal();
		regions_by_duration.insert(reg_ordered_list_t::value_type(duration, ind));
	}
	LLSD new_region(LLSD::emptyArray());
	reg_ordered_list_t::const_reverse_iterator it2_end(regions_by_duration.rend());
	reg_ordered_list_t::const_reverse_iterator it2(regions_by_duration.rbegin());
	for (int i(0); i < max_regions && it2_end != it2; ++i, ++it2)
	{
		new_region.append(reg_map[it2->second]);
	}
	reg_map = new_region;
	return true;
}
}
