/** 
 * @file llmemory.cpp
 * @brief Very special memory allocation/deallocation stuff here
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
#include "linden_common.h"
#include "llthread.h"
#if defined(LL_WINDOWS)
#include "llwin32headerslean.h"
# include <psapi.h>
#elif defined(LL_DARWIN)
# include <sys/types.h>
# include <mach/task.h>
# include <mach/mach_init.h>
#elif LL_SOLARIS
# include <unistd.h>
#endif
#include "llmemory.h"
#include "llsys.h"
#include "llframetimer.h"
#include <atomic>
char* LLMemory::reserveMem = 0;
U32Kilobytes LLMemory::sAvailPhysicalMemInKB(U32_MAX);
U32Kilobytes LLMemory::sMaxPhysicalMemInKB(0);
U32Kilobytes LLMemory::sAllocatedMemInKB(0);
U32Kilobytes LLMemory::sAllocatedPageSizeInKB(0);
U32Kilobytes LLMemory::sMaxHeapSizeInKB(U32_MAX);
BOOL LLMemory::sEnableMemoryFailurePrevention = FALSE;

// Step 0: Commit pressure atomics
std::atomic<U64> LLMemory::sSystemCommitLimit(0);
std::atomic<U64> LLMemory::sSystemCommitTotal(0);
std::atomic<U64> LLMemory::sSystemCommitPeak(0);
std::atomic<U64> LLMemory::sProcessHeadroom(0);
std::atomic<U64> LLMemory::sSelfCommitPrivate(0);
std::atomic<U64> LLMemory::sSelfCommitPagefile(0);
std::atomic<U64> LLMemory::sSelfWorkingSet(0);
std::atomic<U32> LLMemory::sPageSizeKB(0);
std::atomic<bool> LLMemory::sCommitSampleValid(false);

// Step 0: Instance slot registry
std::atomic<int> LLMemory::sMyInstanceSlot(-1);
std::atomic<int> LLMemory::sActiveInstanceCount(0);
void* LLMemory::sMemSlotHandles[8] = {nullptr};
#if __DEBUG_PRIVATE_MEM__
LLPrivateMemoryPoolManager::mem_allocation_info_t LLPrivateMemoryPoolManager::sMemAllocationTracker;
#endif
#ifdef SHOW_ASSERT
void singu_alignment_check_failed(void)
{
	llassert(false);
}
#endif
void LLMemory::initClass()
{
	if (!reserveMem)
	{
		reserveMem = new char[16*1024];
	}
}
void LLMemory::cleanupClass()
{
	delete [] reserveMem;
	reserveMem = NULL;
}
void LLMemory::freeReserve()
{
	delete [] reserveMem;
	reserveMem = NULL;
}
void LLMemory::initMaxHeapSizeGB(F32Gigabytes max_heap_size, BOOL prevent_heap_failure)
{
	sMaxHeapSizeInKB = max_heap_size;
	sEnableMemoryFailurePrevention = prevent_heap_failure ;
}
void LLMemory::updateMemoryInfo()
{
#if LL_WINDOWS
	PROCESS_MEMORY_COUNTERS_EX counters;
	counters.cb = sizeof(counters);
	if (!GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &counters, sizeof(counters)))
	{
		LL_WARNS() << "GetProcessMemoryInfo failed" << LL_ENDL;
		return;
	}
	sAllocatedMemInKB = U64Bytes(counters.WorkingSetSize);
	sAllocatedPageSizeInKB = (counters.PagefileUsage != 0) ? U64Bytes(counters.PagefileUsage) : U64Bytes(counters.PrivateUsage);
	MEMORYSTATUSEX memorystat;
	memorystat.dwLength = sizeof(memorystat);
	if (!GlobalMemoryStatusEx(&memorystat))
	{
		LL_WARNS() << "GlobalMemoryStatusEx failed" << LL_ENDL;
		return;
	}
#if (defined(_WIN64) || defined(__amd64__) || defined(__x86_64__))
	sMaxPhysicalMemInKB = U64Bytes(memorystat.ullTotalPhys);
	sAvailPhysicalMemInKB = U64Bytes(memorystat.ullAvailPhys);
#else
	sMaxPhysicalMemInKB = llmin(U32Kilobytes(U64Bytes(memorystat.ullTotalPhys)), sMaxHeapSizeInKB);
	if (sMaxPhysicalMemInKB > sAllocatedMemInKB)
	{
		sAvailPhysicalMemInKB = U64Bytes(memorystat.ullAvailPhys);;
	}
	else
	{
		sAvailPhysicalMemInKB = U32Kilobytes(0);
	}
#endif
#else
	sAllocatedMemInKB = U64Bytes(LLMemory::getCurrentRSS());
	sMaxPhysicalMemInKB = U64Bytes(U32_MAX);
	sAvailPhysicalMemInKB = U64Bytes(U32_MAX);
#endif
}

void LLMemory::updateCommitPressure()
{
#if LL_WINDOWS
	// 1) System-wide commit from GetPerformanceInfo
	PERFORMANCE_INFORMATION perf;
	perf.cb = sizeof(perf);
	if (GetPerformanceInfo(&perf, sizeof(perf)))
	{
		U64 page_size = perf.PageSize; // bytes
		sPageSizeKB.store(static_cast<U32>(page_size / 1024), std::memory_order_relaxed);
		sSystemCommitLimit.store(perf.CommitLimit * page_size, std::memory_order_relaxed);
		sSystemCommitTotal.store(perf.CommitTotal * page_size, std::memory_order_relaxed);
		sSystemCommitPeak.store(perf.CommitPeak * page_size, std::memory_order_relaxed);
	}
	else
	{
		LL_WARNS_ONCE() << "GetPerformanceInfo failed" << LL_ENDL;
	}

	// 2) Per-process headroom from GlobalMemoryStatusEx
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (GlobalMemoryStatusEx(&memstat))
	{
		sProcessHeadroom.store(memstat.ullAvailPageFile, std::memory_order_relaxed);
	}
	else
	{
		LL_WARNS_ONCE() << "GlobalMemoryStatusEx failed in updateCommitPressure" << LL_ENDL;
	}

	// 3) Self commit from GetProcessMemoryInfo
	PROCESS_MEMORY_COUNTERS_EX pmem;
	pmem.cb = sizeof(pmem);
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmem, sizeof(pmem)))
	{
		sSelfCommitPrivate.store(pmem.PrivateUsage, std::memory_order_relaxed);
		sSelfCommitPagefile.store(pmem.PagefileUsage, std::memory_order_relaxed);
		sSelfWorkingSet.store(pmem.WorkingSetSize, std::memory_order_relaxed);
	}
	else
	{
		LL_WARNS_ONCE() << "GetProcessMemoryInfo failed in updateCommitPressure" << LL_ENDL;
	}

	sCommitSampleValid.store(true, std::memory_order_relaxed);
#else
	// Non-Windows: mark as valid with zero values (no commit pressure tracking)
	sCommitSampleValid.store(false, std::memory_order_relaxed);
#endif
}

// Lock-free accessors
U64 LLMemory::getSystemCommitLimit() noexcept
{
	return sSystemCommitLimit.load(std::memory_order_relaxed);
}

U64 LLMemory::getSystemCommitTotal() noexcept
{
	return sSystemCommitTotal.load(std::memory_order_relaxed);
}

U64 LLMemory::getSystemCommitPeak() noexcept
{
	return sSystemCommitPeak.load(std::memory_order_relaxed);
}

U64 LLMemory::getProcessHeadroom() noexcept
{
	return sProcessHeadroom.load(std::memory_order_relaxed);
}

U64 LLMemory::getSelfCommitPrivate() noexcept
{
	return sSelfCommitPrivate.load(std::memory_order_relaxed);
}

U64 LLMemory::getSelfCommitPagefile() noexcept
{
	return sSelfCommitPagefile.load(std::memory_order_relaxed);
}

U64 LLMemory::getSelfWorkingSet() noexcept
{
	return sSelfWorkingSet.load(std::memory_order_relaxed);
}

U32 LLMemory::getPageSizeKB() noexcept
{
	return sPageSizeKB.load(std::memory_order_relaxed);
}

bool LLMemory::hasValidCommitSample() noexcept
{
	return sCommitSampleValid.load(std::memory_order_relaxed);
}

const LLMemory::CommitPressureSample& LLMemory::getLatestCommitSample() noexcept
{
	// Note: This returns a temporary constructed from atomics.
	// For observational logging, callers should use individual getters.
	// This function exists for API completeness; prefer individual getters.
	static thread_local CommitPressureSample sample;
	sample.system_commit_limit = sSystemCommitLimit.load(std::memory_order_relaxed);
	sample.system_commit_total = sSystemCommitTotal.load(std::memory_order_relaxed);
	sample.system_commit_peak = sSystemCommitPeak.load(std::memory_order_relaxed);
	sample.process_headroom = sProcessHeadroom.load(std::memory_order_relaxed);
	sample.self_commit_private = sSelfCommitPrivate.load(std::memory_order_relaxed);
	sample.self_commit_pagefile = sSelfCommitPagefile.load(std::memory_order_relaxed);
	sample.self_working_set = sSelfWorkingSet.load(std::memory_order_relaxed);
	sample.page_size_kb = sPageSizeKB.load(std::memory_order_relaxed);
	sample.valid = sCommitSampleValid.load(std::memory_order_relaxed);
	return sample;
}

int LLMemory::getInstanceSlot() noexcept
{
	return sMyInstanceSlot.load(std::memory_order_relaxed);
}

int LLMemory::getActiveInstanceCount() noexcept
{
	return sActiveInstanceCount.load(std::memory_order_relaxed);
}

bool LLMemory::hasInstanceSlot() noexcept
{
	return sMyInstanceSlot.load(std::memory_order_relaxed) >= 0;
}

void LLMemory::refreshActiveInstanceCount()
{
#if LL_WINDOWS
	int count = 0;
	for (int i = 0; i < 8; ++i)
	{
		wchar_t name[64];
		swprintf_s(name, 64, L"Local\\AllynViewerMemSlot_v1_%d", i);
		HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, name);
		if (h)
		{
			++count;
			CloseHandle(h);
		}
	}
	if (count < 1)
	{
		count = 1;
	}
	sActiveInstanceCount.store(count, std::memory_order_relaxed);
#endif
}

F32 LLMemory::getMemoryPressureScale()
{
	F32 scale = 1.f;
#if LL_WINDOWS
	refreshActiveInstanceCount();
	updateCommitPressure();
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (!GlobalMemoryStatusEx(&memstat))
	{
		return scale;
	}
	const int instances = llmax(1, getActiveInstanceCount());
	const U64 avail_phys = memstat.ullAvailPhys;
	const U64 total_phys = memstat.ullTotalPhys;
	const U64 self_private = getSelfCommitPrivate();
	const U64 fair_share = total_phys > 0 ? (total_phys * 3ULL / 4ULL) / (U64)instances : 0;
	if (avail_phys < (96ULL << 20))
	{
		scale = llmin(scale, 0.2f);
	}
	else if (avail_phys < (192ULL << 20))
	{
		scale = llmin(scale, 0.35f);
	}
	else if (avail_phys < (384ULL << 20))
	{
		scale = llmin(scale, 0.55f);
	}
	else if (avail_phys < (640ULL << 20))
	{
		scale = llmin(scale, 0.75f);
	}
	if (hasValidCommitSample())
	{
		const U64 limit = getSystemCommitLimit();
		const U64 total = getSystemCommitTotal();
		if (limit > 0)
		{
			const F32 commit_ratio = (F32)((double)total / (double)limit);
			if (commit_ratio > 0.88f)
			{
				scale = llmin(scale, 0.45f);
			}
			if (commit_ratio > 0.94f)
			{
				scale = llmin(scale, 0.3f);
			}
			if (commit_ratio > 0.97f)
			{
				scale = llmin(scale, 0.2f);
			}
		}
	}
	if (fair_share > 0 && self_private > fair_share)
	{
		const F32 over = (F32)((double)fair_share / (double)self_private);
		scale = llmin(scale, llclamp(over, 0.25f, 1.f));
	}
#endif
	return llclamp(scale, 0.15f, 1.f);
}

bool LLMemory::isSystemMemoryCritical()
{
	return getMemoryPressureScale() <= 0.2f;
}

int LLMemory::getRecommendedMaxInstances()
{
	int max_instances = 6;
#if LL_WINDOWS
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (GlobalMemoryStatusEx(&memstat))
	{
		const U64 total_gb = memstat.ullTotalPhys / (1024ULL * 1024ULL * 1024ULL);
		if (total_gb < 10)
		{
			max_instances = 2;
		}
		else if (total_gb < 14)
		{
			max_instances = 3;
		}
		else if (total_gb < 20)
		{
			max_instances = 4;
		}
		else if (total_gb < 28)
		{
			max_instances = 5;
		}
	}
#endif
	return max_instances;
}
void* LLMemory::tryToAlloc(void* address, U32 size)
{
#if LL_WINDOWS
	address = VirtualAlloc(address, size, MEM_RESERVE | MEM_TOP_DOWN, PAGE_NOACCESS) ;
	if(address)
	{
		if(!VirtualFree(address, 0, MEM_RELEASE))
		{
			LL_ERRS() << "error happens when free some memory reservation." << LL_ENDL ;
		}
	}
	return address ;
#else
	return (void*)0x01 ;
#endif
}
void LLMemory::logMemoryInfo(BOOL update)
{
	if(update)
	{
		updateMemoryInfo() ;
		LLPrivateMemoryPoolManager::getInstance()->updateStatistics() ;
	}
	LL_INFOS() << "Current allocated physical memory(KB): " << sAllocatedMemInKB << LL_ENDL ;
	LL_INFOS() << "Current allocated page size (KB): " << sAllocatedPageSizeInKB << LL_ENDL ;
	LL_INFOS() << "Current available physical memory(KB): " << sAvailPhysicalMemInKB << LL_ENDL ;
	LL_INFOS() << "Current max usable memory(KB): " << sMaxPhysicalMemInKB << LL_ENDL ;
	LL_INFOS() << "--- private pool information -- " << LL_ENDL ;
	LL_INFOS() << "Total reserved (KB): " << LLPrivateMemoryPoolManager::getInstance()->mTotalReservedSize / 1024 << LL_ENDL ;
	LL_INFOS() << "Total allocated (KB): " << LLPrivateMemoryPoolManager::getInstance()->mTotalAllocatedSize / 1024 << LL_ENDL ;
}
bool LLMemory::isMemoryPoolLow()
{
	static const U32Megabytes LOW_MEMORY_POOL_THRESHOLD(64);
	const static U32Megabytes MAX_SIZE_CHECKED_MEMORY_BLOCK(64);
	static void* last_reserved_address = NULL ;
	if(!sEnableMemoryFailurePrevention)
	{
		return false ;
	}
	if(sAvailPhysicalMemInKB < (LOW_MEMORY_POOL_THRESHOLD / 4))
	{
		return true ;
	}
	if(sAllocatedPageSizeInKB + (LOW_MEMORY_POOL_THRESHOLD / 4) > sMaxHeapSizeInKB)
	{
		return true ;
	}
	bool is_low = (S32)(sAvailPhysicalMemInKB < LOW_MEMORY_POOL_THRESHOLD
						|| sAllocatedPageSizeInKB + LOW_MEMORY_POOL_THRESHOLD > sMaxHeapSizeInKB) ;
	if(!is_low)
	{
		if(!last_reserved_address)
		{
			last_reserved_address = LLMemory::tryToAlloc(last_reserved_address, MAX_SIZE_CHECKED_MEMORY_BLOCK.value()) ;
		}
		else
		{
			last_reserved_address = LLMemory::tryToAlloc(last_reserved_address, MAX_SIZE_CHECKED_MEMORY_BLOCK.value()) ;
			if(!last_reserved_address)
			{
				last_reserved_address = LLMemory::tryToAlloc(last_reserved_address, MAX_SIZE_CHECKED_MEMORY_BLOCK.value()) ;
			}
		}
		is_low = !last_reserved_address ;
	}
	return is_low ;
}
U32Kilobytes LLMemory::getAvailableMemKB()
{
	return sAvailPhysicalMemInKB;
}
U32Kilobytes LLMemory::getMaxMemKB()
{
	return sMaxPhysicalMemInKB;
}
U32Kilobytes LLMemory::getAllocatedMemKB()
{
	return sAllocatedMemInKB;
}
#if defined(LL_WINDOWS)
U64 LLMemory::getCurrentRSS()
{
	PROCESS_MEMORY_COUNTERS counters;
	if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
	{
		LL_WARNS() << "GetProcessMemoryInfo failed" << LL_ENDL;
		return 0;
	}
	return counters.WorkingSetSize;
}
#elif defined(LL_DARWIN)
U64 LLMemory::getCurrentRSS()
{
	U64 residentSize = 0;
	mach_task_basic_info_data_t basicInfo;
	mach_msg_type_number_t  basicInfoCount = MACH_TASK_BASIC_INFO_COUNT;
	if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&basicInfo, &basicInfoCount) == KERN_SUCCESS)
	{
		residentSize = basicInfo.virtual_size;
	}
	else
	{
		LL_WARNS() << "task_info failed" << LL_ENDL;
	}
	return residentSize;
}
#else
U64 LLMemory::getCurrentRSS()
{
	return 0;
}
#endif
#if MEM_TRACK_MEM
#include "llframetimer.h"
LLMemTracker* LLMemTracker::sInstance = NULL ;
LLMemTracker::LLMemTracker()
{
	mLastAllocatedMem = LLMemory::getCurrentRSS() ;
	mCapacity = 128 ;
	mCurIndex = 0 ;
	mCounter = 0 ;
	mDrawnIndex = 0 ;
	mPaused = FALSE ;
	mMutexp = new LLMutex() ;
	mStringBuffer = new char*[128] ;
	mStringBuffer[0] = new char[mCapacity * 128] ;
	for(S32 i = 1 ; i < mCapacity ; i++)
	{
		mStringBuffer[i] = mStringBuffer[i-1] + 128 ;
	}
}
LLMemTracker::~LLMemTracker()
{
	delete[] mStringBuffer[0] ;
	delete[] mStringBuffer;
	delete mMutexp ;
}
LLMemTracker* LLMemTracker::getInstance()
{
	if(!sInstance)
	{
		sInstance = new LLMemTracker() ;
	}
	return sInstance ;
}
void LLMemTracker::release()
{
	if(sInstance)
	{
		delete sInstance ;
		sInstance = NULL ;
	}
}
void LLMemTracker::track(const char* function, const int line)
{
	static const S32 MIN_ALLOCATION = 0 ;
	if(mPaused)
	{
		return ;
	}
	U64 allocated_mem = LLMemory::getCurrentRSS() ;
	LLMutexLock lock(mMutexp) ;
	S32 delta_mem = allocated_mem - mLastAllocatedMem ;
	mLastAllocatedMem = allocated_mem ;
	if(delta_mem <= 0)
	{
		return ;
	}
	if(delta_mem < MIN_ALLOCATION)
	{
		return ;
	}
	char* buffer = mStringBuffer[mCurIndex++] ;
	F32 time = (F32)LLFrameTimer::getElapsedSeconds() ;
	S32 hours = (S32)(time / (60*60));
	S32 mins = (S32)((time - hours*(60*60)) / 60);
	S32 secs = (S32)((time - hours*(60*60) - mins*60));
	strcpy(buffer, function) ;
	sprintf(buffer + strlen(function), " line: %d DeltaMem: %d (bytes) Time: %d:%02d:%02d", line, delta_mem, hours,mins,secs) ;
	if(mCounter < mCapacity)
	{
		mCounter++ ;
	}
	if(mCurIndex >= mCapacity)
	{
		mCurIndex = 0 ;
	}
}
void LLMemTracker::preDraw(BOOL pause)
{
	mMutexp->lock() ;
	mPaused = pause ;
	mDrawnIndex = mCurIndex - 1;
	mNumOfDrawn = 0 ;
}
void LLMemTracker::postDraw()
{
	mMutexp->unlock() ;
}
const char* LLMemTracker::getNextLine()
{
	if(mNumOfDrawn >= mCounter)
	{
		return NULL ;
	}
	mNumOfDrawn++;
	if(mDrawnIndex < 0)
	{
		mDrawnIndex = mCapacity - 1 ;
	}
	return mStringBuffer[mDrawnIndex--] ;
}
#endif
const U32 ATOMIC_MEM_SLOT = 16 ;
const U32 MIN_BLOCK_SIZES[LLPrivateMemoryPool::SUPER_ALLOCATION] = {2 << 10, 4 << 10, 16 << 10} ;
const U32 MAX_BLOCK_SIZES[LLPrivateMemoryPool::SUPER_ALLOCATION] = {64 << 10, 1 << 20, 4 << 20} ;
const U32 MIN_SLOT_SIZES[LLPrivateMemoryPool::SUPER_ALLOCATION]  = {ATOMIC_MEM_SLOT, 2 << 10, 512 << 10};
const U32 MAX_SLOT_SIZES[LLPrivateMemoryPool::SUPER_ALLOCATION]  = {(2 << 10) - ATOMIC_MEM_SLOT, (512 - 2) << 10, 4 << 20};
const U32 CUT_OFF_SIZE = (64 << 10) ;
const U32 MAX_NUM_SLOTS_IN_A_BLOCK = llmin(MIN_BLOCK_SIZES[0] / ATOMIC_MEM_SLOT, ATOMIC_MEM_SLOT * 8) ;
U32 align(U32 val)
{
	U32 aligned = (val / ATOMIC_MEM_SLOT) * ATOMIC_MEM_SLOT ;
	if(aligned < val)
	{
		aligned += ATOMIC_MEM_SLOT ;
	}
	return aligned ;
}
LLPrivateMemoryPool::LLMemoryBlock::LLMemoryBlock()
{
}
LLPrivateMemoryPool::LLMemoryBlock::~LLMemoryBlock()
{
}
void LLPrivateMemoryPool::LLMemoryBlock::init(char* buffer, U32 buffer_size, U32 slot_size)
{
	mBuffer = buffer ;
	mBufferSize = buffer_size ;
	mSlotSize = slot_size ;
	mTotalSlots = buffer_size / mSlotSize ;
	llassert_always(buffer_size / mSlotSize <= MAX_NUM_SLOTS_IN_A_BLOCK) ;
	mAllocatedSlots = 0 ;
	mDummySize = 0 ;
	if(mTotalSlots > 32)
	{
		mDummySize = ATOMIC_MEM_SLOT ;
		mTotalSlots -= (mDummySize + mSlotSize - 1) / mSlotSize ;
		mUsageBits = 0 ;
		S32 usage_bit_len = (mTotalSlots + 31) / 32 ;
		for(S32 i = 0 ; i < usage_bit_len - 1 ; i++)
		{
			*((U32*)mBuffer + i) = 0 ;
		}
		for(S32 i = usage_bit_len - 1 ; i < (S32)(mDummySize / sizeof(U32)) ; i++)
		{
			*((U32*)mBuffer + i) = 0xffffffff ;
		}
		if(mTotalSlots & 31)
		{
			*((U32*)mBuffer + usage_bit_len - 2) = (0xffffffff << (mTotalSlots & 31)) ;
		}
	}
	else
	{
		mUsageBits = 0 ;
		if(mTotalSlots & 31)
		{
			mUsageBits = (0xffffffff << (mTotalSlots & 31)) ;
		}
	}
	mSelf = this ;
	mNext = NULL ;
	mPrev = NULL ;
	llassert_always(mTotalSlots > 0) ;
}
void LLPrivateMemoryPool::LLMemoryBlock::setBuffer(char* buffer, U32 buffer_size)
{
	mBuffer = buffer ;
	mBufferSize = buffer_size ;
	mSelf = NULL ;
	mTotalSlots = 0 ;
}
char* LLPrivateMemoryPool::LLMemoryBlock::allocate()
{
	llassert_always(mAllocatedSlots < mTotalSlots) ;
	U32* bits = NULL ;
	U32  k = 0 ;
	if(mUsageBits != 0xffffffff)
	{
		bits = &mUsageBits ;
	}
	else if(mDummySize > 0)
	{
		for(S32 i = 0 ; i < (S32)(mDummySize / sizeof(U32)); i++)
		{
			if(*((U32*)mBuffer + i) != 0xffffffff)
			{
				bits = (U32*)mBuffer + i ;
				k = i + 1 ;
				break ;
			}
		}
	}
	S32 idx = 0 ;
	U32 tmp = *bits ;
	for(; tmp & 1 ; tmp >>= 1, idx++) ;
	if(!idx)
	{
		*bits |= 1 ;
	}
	else
	{
		*bits |= (1 << idx) ;
	}
	mAllocatedSlots++ ;
	return mBuffer + mDummySize + (k * 32 + idx) * mSlotSize ;
}
void  LLPrivateMemoryPool::LLMemoryBlock::freeMem(void* addr)
{
	U32 idx = (static_cast<U32>((char*)addr - mBuffer) - mDummySize) / mSlotSize ;
	U32* bits = &mUsageBits ;
	if(idx >= 32)
	{
		bits = (U32*)mBuffer + (idx - 32) / 32 ;
	}
	if(idx & 31)
	{
		*bits &= ~(1 << (idx & 31)) ;
	}
	else
	{
		*bits &= ~1 ;
	}
	mAllocatedSlots-- ;
}
void  LLPrivateMemoryPool::LLMemoryBlock::resetBitMap()
{
	for(S32 i = 0 ; i < (S32)(mDummySize / sizeof(U32)) ; i++)
	{
		*((U32*)mBuffer + i) = 0 ;
	}
	mUsageBits = 0 ;
}
LLPrivateMemoryPool::LLMemoryChunk::LLMemoryChunk()
{
}
LLPrivateMemoryPool::LLMemoryChunk::~LLMemoryChunk()
{
}
void LLPrivateMemoryPool::LLMemoryChunk::init(char* buffer, U32 buffer_size, U32 min_slot_size, U32 max_slot_size, U32 min_block_size, U32 max_block_size)
{
	mBuffer = buffer ;
	mBufferSize = buffer_size ;
	mAlloatedSize = 0 ;
	mMetaBuffer = mBuffer + sizeof(LLMemoryChunk) ;
	mMinBlockSize = min_block_size;
	mMinSlotSize = min_slot_size;
	mMaxSlotSize = max_slot_size ;
	mBlockLevels = mMaxSlotSize / mMinSlotSize ;
	mPartitionLevels = max_block_size / mMinBlockSize + 1 ;
	S32 max_num_blocks = (buffer_size - sizeof(LLMemoryChunk) - mBlockLevels * sizeof(LLMemoryBlock*) - mPartitionLevels * sizeof(LLMemoryBlock*)) /
		                 (mMinBlockSize + sizeof(LLMemoryBlock)) ;
	mBlocks = (LLMemoryBlock*)mMetaBuffer ;
	mAvailBlockList = (LLMemoryBlock**)((char*)mBlocks + sizeof(LLMemoryBlock) * max_num_blocks) ;
	mFreeSpaceList = (LLMemoryBlock**)((char*)mAvailBlockList + sizeof(LLMemoryBlock*) * mBlockLevels) ;
	mDataBuffer = (char*)mFreeSpaceList + sizeof(LLMemoryBlock*) * mPartitionLevels ;
	mDataBuffer = mBuffer + align(mDataBuffer - mBuffer) ;
	for(U32 i = 0 ; i < mBlockLevels; i++)
	{
		mAvailBlockList[i] = NULL ;
	}
	for(U32 i = 0 ; i < mPartitionLevels ; i++)
	{
		mFreeSpaceList[i] = NULL ;
	}
	mBlocks[0].mPrev = NULL ;
	mBlocks[0].mNext = NULL ;
	mBlocks[0].setBuffer(mDataBuffer, buffer_size - (mDataBuffer - mBuffer)) ;
	addToFreeSpace(&mBlocks[0]) ;
	mNext = NULL ;
	mPrev = NULL ;
}
U32 LLPrivateMemoryPool::LLMemoryChunk::getMaxOverhead(U32 data_buffer_size, U32 min_slot_size,
													   U32 max_slot_size, U32 min_block_size, U32 max_block_size)
{
	if(data_buffer_size / min_slot_size < 64)
	{
		U32 overhead = sizeof(LLMemoryChunk) + (data_buffer_size / min_block_size) * sizeof(LLMemoryBlock) +
			sizeof(LLMemoryBlock*) * (max_slot_size / min_slot_size) + sizeof(LLMemoryBlock*) * (max_block_size / min_block_size + 1) ;
		overhead = ((overhead + min_block_size - 1) / min_block_size) * min_block_size ;
		return overhead ;
	}
	else
	{
		return 0 ;
	}
}
char* LLPrivateMemoryPool::LLMemoryChunk::allocate(U32 size)
{
	if(mMinSlotSize > size)
	{
		size = mMinSlotSize ;
	}
	if(mAlloatedSize + size  > mBufferSize - (mDataBuffer - mBuffer))
	{
		return NULL ;
	}
	char* p = NULL ;
	U32 blk_idx = getBlockLevel(size);
	LLMemoryBlock* blk = NULL ;
	if(mAvailBlockList[blk_idx])
	{
		blk = mAvailBlockList[blk_idx] ;
		p = blk->allocate() ;
		if(blk->isFull())
		{
			popAvailBlockList(blk_idx) ;
		}
	}
	if(!p)
	{
		blk = addBlock(blk_idx) ;
		if(blk)
		{
			p = blk->allocate() ;
			if(blk->isFull())
			{
				popAvailBlockList(blk_idx) ;
			}
		}
	}
	if(!p)
	{
		for(S32 i = blk_idx + 1 ; i < mBlockLevels; i++)
		{
			if(mAvailBlockList[i])
			{
				blk = mAvailBlockList[i] ;
				p = blk->allocate() ;
				if(blk->isFull())
				{
					popAvailBlockList(i) ;
				}
				break ;
			}
		}
	}
	if(p && blk)
	{
		mAlloatedSize += blk->getSlotSize() ;
	}
	return p ;
}
void LLPrivateMemoryPool::LLMemoryChunk::freeMem(void* addr)
{
	U32 blk_idx = getPageIndex((char*)addr);
	LLMemoryBlock* blk = (LLMemoryBlock*)(mMetaBuffer + blk_idx * sizeof(LLMemoryBlock)) ;
	blk = blk->mSelf ;
	bool was_full = blk->isFull() ;
	blk->freeMem(addr) ;
	mAlloatedSize -= blk->getSlotSize() ;
	if(blk->empty())
	{
		removeBlock(blk) ;
	}
	else if(was_full)
	{
		addToAvailBlockList(blk) ;
	}
}
bool LLPrivateMemoryPool::LLMemoryChunk::empty()
{
	return !mAlloatedSize ;
}
bool LLPrivateMemoryPool::LLMemoryChunk::containsAddress(const char* addr) const
{
	return (size_t)mBuffer <= (size_t)addr && (size_t)mBuffer + mBufferSize > (size_t)addr ;
}
void LLPrivateMemoryPool::LLMemoryChunk::dump()
{
#if 0
	for(S32 i = 0 ; i < mPartitionLevels ; i++)
	{
		LLMemoryBlock* blk = mFreeSpaceList[i] ;
		while(blk)
		{
			blk_list.push_back(blk) ;
			blk = blk->mNext ;
		}
	}
	std::sort(blk_list.begin(), blk_list.end(), LLMemoryBlock::CompareAddress());
	U32 total_size = blk_list[0]->getBufferSize() ;
	for(U32 i = 1 ; i < blk_list.size(); i++)
	{
		total_size += blk_list[i]->getBufferSize() ;
		if((U32)blk_list[i]->getBuffer() < (U32)blk_list[i-1]->getBuffer() + blk_list[i-1]->getBufferSize())
		{
			LL_ERRS() << "buffer corrupted." << LL_ENDL ;
		}
	}
	llassert_always(total_size + mMinBlockSize >= mBufferSize - ((U32)mDataBuffer - (U32)mBuffer)) ;
	U32 blk_num = (mBufferSize - (mDataBuffer - mBuffer)) / mMinBlockSize ;
	for(U32 i = 0 ; i < blk_num ; )
	{
		LLMemoryBlock* blk = &mBlocks[i] ;
		if(blk->mSelf)
		{
			U32 end = blk->getBufferSize() / mMinBlockSize ;
			for(U32 j = 0 ; j < end ; j++)
			{
				llassert_always(blk->mSelf == blk || !blk->mSelf) ;
			}
			i += end ;
		}
		else
		{
			LL_ERRS() << "gap happens" << LL_ENDL ;
		}
	}
#endif
#if 0
	LL_INFOS() << "---------------------------" << LL_ENDL ;
	LL_INFOS() << "Chunk buffer: " << (U32)getBuffer() << " size: " << getBufferSize() << LL_ENDL ;
	LL_INFOS() << "available blocks ... " << LL_ENDL ;
	for(S32 i = 0 ; i < mBlockLevels ; i++)
	{
		LLMemoryBlock* blk = mAvailBlockList[i] ;
		while(blk)
		{
			LL_INFOS() << "blk buffer " << (U32)blk->getBuffer() << " size: " << blk->getBufferSize() << LL_ENDL ;
			blk = blk->mNext ;
		}
	}
	LL_INFOS() << "free blocks ... " << LL_ENDL ;
	for(S32 i = 0 ; i < mPartitionLevels ; i++)
	{
		LLMemoryBlock* blk = mFreeSpaceList[i] ;
		while(blk)
		{
			LL_INFOS() << "blk buffer " << (U32)blk->getBuffer() << " size: " << blk->getBufferSize() << LL_ENDL ;
			blk = blk->mNext ;
		}
	}
#endif
}
U32 LLPrivateMemoryPool::LLMemoryChunk::calcBlockSize(U32 slot_size)
{
	U32 block_size;
	U32 cut_off_size = llmin(CUT_OFF_SIZE, (U32)(mMinBlockSize << 5)) ;
	if((slot_size << 5) <= mMinBlockSize)
	{
		block_size = mMinBlockSize ;
	}
	else if(slot_size >= cut_off_size)
	{
		block_size = (slot_size / mMinBlockSize) * mMinBlockSize ;
		if(block_size < slot_size)
		{
			block_size += mMinBlockSize ;
		}
	}
	else
	{
		if((slot_size << 5) >= cut_off_size)
		{
			block_size = cut_off_size ;
		}
		else
		{
			block_size = ((slot_size << 5) / mMinBlockSize) * mMinBlockSize ;
		}
	}
	llassert_always(block_size >= slot_size) ;
	return block_size ;
}
LLPrivateMemoryPool::LLMemoryBlock* LLPrivateMemoryPool::LLMemoryChunk::addBlock(U32 blk_idx)
{
	U32 slot_size = mMinSlotSize * (blk_idx + 1) ;
	U32 preferred_block_size = calcBlockSize(slot_size) ;
	U16 idx = getPageLevel(preferred_block_size);
	LLMemoryBlock* blk = NULL ;
	if(mFreeSpaceList[idx])
	{
		blk = createNewBlock(mFreeSpaceList[idx], preferred_block_size, slot_size, blk_idx) ;
	}
	else if(mFreeSpaceList[mPartitionLevels - 1])
	{
		blk = createNewBlock(mFreeSpaceList[mPartitionLevels - 1], preferred_block_size, slot_size, blk_idx) ;
	}
	else
	{
		S32 min_idx = 0 ;
		if(slot_size > mMinBlockSize)
		{
			min_idx = getPageLevel(slot_size) ;
		}
		for(S32 i = (S32)idx - 1 ; i >= min_idx ; i--)
		{
			if(mFreeSpaceList[i])
			{
				U32 new_preferred_block_size = mFreeSpaceList[i]->getBufferSize();
				new_preferred_block_size = (new_preferred_block_size / mMinBlockSize) * mMinBlockSize ;
				if(new_preferred_block_size >= slot_size)
				{
					blk = createNewBlock(mFreeSpaceList[i], new_preferred_block_size, slot_size, blk_idx) ;
				}
				break ;
			}
		}
		if(!blk)
		{
			for(U16 i = idx + 1 ; i < mPartitionLevels - 1; i++)
			{
				if(mFreeSpaceList[i])
				{
					blk = createNewBlock(mFreeSpaceList[i], preferred_block_size, slot_size, blk_idx) ;
					break ;
				}
			}
		}
	}
	return blk ;
}
LLPrivateMemoryPool::LLMemoryBlock* LLPrivateMemoryPool::LLMemoryChunk::createNewBlock(LLMemoryBlock* blk, U32 buffer_size, U32 slot_size, U32 blk_idx)
{
	removeFromFreeSpace(blk) ;
	U32 new_free_blk_size = blk->getBufferSize() - buffer_size ;
	if(new_free_blk_size < mMinBlockSize)
	{
		new_free_blk_size = 0 ;
	}
	if(new_free_blk_size > 0)
	{
		LLMemoryBlock* next_blk = blk + (buffer_size / mMinBlockSize) ;
		next_blk->mPrev = NULL ;
		next_blk->mNext = NULL ;
		next_blk->setBuffer(blk->getBuffer() + buffer_size, new_free_blk_size) ;
		addToFreeSpace(next_blk) ;
	}
	blk->init(blk->getBuffer(), buffer_size, slot_size) ;
	mAvailBlockList[blk_idx] = blk ;
	U32 end = (buffer_size / mMinBlockSize) ;
	for(U32 i = 1 ; i < end ; i++)
	{
		(blk + i)->mSelf = blk ;
	}
	return blk ;
}
void LLPrivateMemoryPool::LLMemoryChunk::removeBlock(LLMemoryBlock* blk)
{
	if(blk->mPrev)
	{
		blk->mPrev->mNext = blk->mNext ;
	}
	if(blk->mNext)
	{
		blk->mNext->mPrev = blk->mPrev ;
	}
	U32 blk_idx = getBlockLevel(blk->getSlotSize());
	if(mAvailBlockList[blk_idx] == blk)
	{
		mAvailBlockList[blk_idx] = blk->mNext ;
	}
	blk->mNext = NULL ;
	blk->mPrev = NULL ;
	blk->setBuffer(blk->getBuffer(), blk->getBufferSize()) ;
#if 1
	if(blk->getBuffer() > mDataBuffer)
	{
		if((blk - 1)->mSelf->isFree())
		{
			LLMemoryBlock* left_blk = (blk - 1)->mSelf ;
			removeFromFreeSpace((blk - 1)->mSelf);
			left_blk->setBuffer(left_blk->getBuffer(), left_blk->getBufferSize() + blk->getBufferSize()) ;
			blk = left_blk ;
		}
	}
	if(blk->getBuffer() + blk->getBufferSize() <= mBuffer + mBufferSize - mMinBlockSize)
	{
		U32 d = blk->getBufferSize() / mMinBlockSize ;
		if((blk + d)->isFree())
		{
			LLMemoryBlock* right_blk = blk + d ;
			removeFromFreeSpace(blk + d) ;
			blk->setBuffer(blk->getBuffer(), blk->getBufferSize() + right_blk->getBufferSize()) ;
		}
	}
#endif
	addToFreeSpace(blk) ;
	return ;
}
void LLPrivateMemoryPool::LLMemoryChunk::popAvailBlockList(U32 blk_idx)
{
	if(mAvailBlockList[blk_idx])
	{
		LLMemoryBlock* next = mAvailBlockList[blk_idx]->mNext ;
		if(next)
		{
			next->mPrev = NULL ;
		}
		mAvailBlockList[blk_idx]->mPrev = NULL ;
		mAvailBlockList[blk_idx]->mNext = NULL ;
		mAvailBlockList[blk_idx] = next ;
	}
}
void LLPrivateMemoryPool::LLMemoryChunk::addToFreeSpace(LLMemoryBlock* blk)
{
	llassert_always(!blk->mPrev) ;
	llassert_always(!blk->mNext) ;
	U16 free_idx = blk->getBufferSize() / mMinBlockSize - 1;
	(blk + free_idx)->mSelf = blk ;
	free_idx = llmin(free_idx, (U16)(mPartitionLevels - 1)) ;
	blk->mNext = mFreeSpaceList[free_idx] ;
	if(mFreeSpaceList[free_idx])
	{
		mFreeSpaceList[free_idx]->mPrev = blk ;
	}
	mFreeSpaceList[free_idx] = blk ;
	blk->mPrev = NULL ;
	blk->mSelf = blk ;
	return ;
}
void LLPrivateMemoryPool::LLMemoryChunk::removeFromFreeSpace(LLMemoryBlock* blk)
{
	U16 free_idx = blk->getBufferSize() / mMinBlockSize - 1;
	free_idx = llmin(free_idx, (U16)(mPartitionLevels - 1)) ;
	if(mFreeSpaceList[free_idx] == blk)
	{
		mFreeSpaceList[free_idx] = blk->mNext ;
	}
	if(blk->mPrev)
	{
		blk->mPrev->mNext = blk->mNext ;
	}
	if(blk->mNext)
	{
		blk->mNext->mPrev = blk->mPrev ;
	}
	blk->mNext = NULL ;
	blk->mPrev = NULL ;
	blk->mSelf = NULL ;
	return ;
}
void LLPrivateMemoryPool::LLMemoryChunk::addToAvailBlockList(LLMemoryBlock* blk)
{
	llassert_always(!blk->mPrev) ;
	llassert_always(!blk->mNext) ;
	U32 blk_idx = getBlockLevel(blk->getSlotSize());
	blk->mNext = mAvailBlockList[blk_idx] ;
	if(blk->mNext)
	{
		blk->mNext->mPrev = blk ;
	}
	blk->mPrev = NULL ;
	mAvailBlockList[blk_idx] = blk ;
	return ;
}
U32 LLPrivateMemoryPool::LLMemoryChunk::getPageIndex(char const* addr)
{
	return static_cast<U32>(addr - mDataBuffer) / mMinBlockSize ;
}
U32 LLPrivateMemoryPool::LLMemoryChunk::getBlockLevel(U32 size)
{
	llassert(size >= mMinSlotSize && size <= mMaxSlotSize) ;
	return (size + mMinSlotSize - 1) / mMinSlotSize - 1 ;
}
U16 LLPrivateMemoryPool::LLMemoryChunk::getPageLevel(U32 size)
{
	U16 level = size / mMinBlockSize - 1 ;
	if(level >= mPartitionLevels)
	{
		level = mPartitionLevels - 1 ;
	}
	return level ;
}
const U32 CHUNK_SIZE = 4 << 20 ;
const U32 LARGE_CHUNK_SIZE = 4 * CHUNK_SIZE ;
LLPrivateMemoryPool::LLPrivateMemoryPool(S32 type, U32 max_pool_size) :
	mMutexp(NULL),
	mReservedPoolSize(0),
	mHashFactor(1),
	mType(type),
	mMaxPoolSize(max_pool_size)
{
	if(type == STATIC_THREADED || type == VOLATILE_THREADED)
	{
		mMutexp = new LLMutex() ;
	}
	for(S32 i = 0 ; i < SUPER_ALLOCATION ; i++)
	{
		mChunkList[i] = NULL ;
	}
	mNumOfChunks = 0 ;
}
LLPrivateMemoryPool::~LLPrivateMemoryPool()
{
	destroyPool();
	delete mMutexp ;
}
char* LLPrivateMemoryPool::allocate(U32 size)
{
	if(!size)
	{
		return NULL ;
	}
	if(size >= CHUNK_SIZE)
	{
		return (char*)ll_aligned_malloc_16(size) ;
	}
	char* p = NULL ;
	S32 chunk_idx = getChunkIndex(size) ;
	lock() ;
	LLMemoryChunk* chunk = mChunkList[chunk_idx];
	while(chunk)
	{
		if((p = chunk->allocate(size)))
		{
			break ;
		}
		chunk = chunk->mNext ;
	}
	if(!p)
	{
		if(mReservedPoolSize + CHUNK_SIZE > mMaxPoolSize)
		{
			chunk = mChunkList[chunk_idx];
			while(chunk)
			{
				if((p = chunk->allocate(size)))
				{
					break ;
				}
				chunk = chunk->mNext ;
			}
		}
		else
		{
			chunk = addChunk(chunk_idx) ;
			if(chunk)
			{
				p = chunk->allocate(size) ;
			}
		}
	}
	unlock() ;
	if(!p)
	{
		static bool to_log = true ;
		if(to_log)
		{
			LL_WARNS() << "The memory pool overflows, now using heap directly!" << LL_ENDL ;
			to_log = false ;
		}
		return (char*)ll_aligned_malloc_16(size) ;
	}
	return p ;
}
void LLPrivateMemoryPool::freeMem(void* addr)
{
	if(!addr)
	{
		return ;
	}
	lock() ;
	LLMemoryChunk* chunk = findChunk((char*)addr) ;
	if(!chunk)
	{
		ll_aligned_free_16(addr) ;
	}
	else
	{
		chunk->freeMem(addr) ;
		if(chunk->empty())
		{
			removeChunk(chunk) ;
		}
	}
	unlock() ;
}
void LLPrivateMemoryPool::dump()
{
}
U32 LLPrivateMemoryPool::getTotalAllocatedSize()
{
	U32 total_allocated = 0 ;
	LLMemoryChunk* chunk ;
	for(S32 i = 0 ; i < SUPER_ALLOCATION ; i++)
	{
		chunk = mChunkList[i];
		while(chunk)
		{
			total_allocated += chunk->getAllocatedSize() ;
			chunk = chunk->mNext ;
		}
	}
	return total_allocated ;
}
void LLPrivateMemoryPool::lock()
{
	if(mMutexp)
	{
		mMutexp->lock() ;
	}
}
void LLPrivateMemoryPool::unlock()
{
	if(mMutexp)
	{
		mMutexp->unlock() ;
	}
}
S32  LLPrivateMemoryPool::getChunkIndex(U32 size)
{
	S32 i ;
	for(i = 0 ; size > MAX_SLOT_SIZES[i]; i++);
	llassert_always(i < SUPER_ALLOCATION);
	return i ;
}
void  LLPrivateMemoryPool::destroyPool()
{
	lock() ;
	if(mNumOfChunks > 0)
	{
		LL_WARNS() << "There is some memory not freed when destroy the memory pool!" << LL_ENDL ;
	}
	mNumOfChunks = 0 ;
	mChunkHashList.clear() ;
	mHashFactor = 1 ;
	for(S32 i = 0 ; i < SUPER_ALLOCATION ; i++)
	{
		mChunkList[i] = NULL ;
	}
	unlock() ;
}
bool LLPrivateMemoryPool::checkSize(U32 asked_size)
{
	if(mReservedPoolSize + asked_size > mMaxPoolSize)
	{
		LL_INFOS() << "Max pool size: " << mMaxPoolSize << LL_ENDL ;
		LL_INFOS() << "Total reserved size: " << mReservedPoolSize + asked_size << LL_ENDL ;
		LL_INFOS() << "Total_allocated Size: " << getTotalAllocatedSize() << LL_ENDL ;
		return false ;
	}
	return true ;
}
LLPrivateMemoryPool::LLMemoryChunk* LLPrivateMemoryPool::addChunk(S32 chunk_index)
{
	U32 preferred_size ;
	U32 overhead ;
	if(chunk_index < LARGE_ALLOCATION)
	{
		preferred_size = CHUNK_SIZE ;
		overhead = LLMemoryChunk::getMaxOverhead(preferred_size, MIN_SLOT_SIZES[chunk_index],
			MAX_SLOT_SIZES[chunk_index], MIN_BLOCK_SIZES[chunk_index], MAX_BLOCK_SIZES[chunk_index]) ;
	}
	else
	{
		preferred_size = LARGE_CHUNK_SIZE ;
		overhead = LLMemoryChunk::getMaxOverhead(preferred_size, MIN_SLOT_SIZES[chunk_index],
			MAX_SLOT_SIZES[chunk_index], MIN_BLOCK_SIZES[chunk_index], MAX_BLOCK_SIZES[chunk_index]) ;
	}
	if(!checkSize(preferred_size + overhead))
	{
		return NULL ;
	}
	mReservedPoolSize += preferred_size + overhead ;
	char* buffer = (char*)ll_aligned_malloc_16(preferred_size + overhead) ;
	if(!buffer)
	{
		return NULL ;
	}
	LLMemoryChunk* chunk = new (buffer) LLMemoryChunk() ;
	chunk->init(buffer, preferred_size + overhead, MIN_SLOT_SIZES[chunk_index],
		MAX_SLOT_SIZES[chunk_index], MIN_BLOCK_SIZES[chunk_index], MAX_BLOCK_SIZES[chunk_index]) ;
	{
		if(!mChunkList[chunk_index])
		{
			mChunkList[chunk_index] = chunk ;
		}
		else
		{
			LLMemoryChunk* cur = mChunkList[chunk_index] ;
			while(cur->mNext)
			{
				cur = cur->mNext ;
			}
			cur->mNext = chunk ;
			chunk->mPrev = cur ;
		}
	}
	addToHashTable(chunk) ;
	mNumOfChunks++;
	return chunk ;
}
void LLPrivateMemoryPool::removeChunk(LLMemoryChunk* chunk)
{
	if(!chunk)
	{
		return ;
	}
	for(S32 i = 0 ; i < SUPER_ALLOCATION ; i++)
	{
		if(mChunkList[i] == chunk)
		{
			mChunkList[i] = chunk->mNext ;
		}
	}
	if(chunk->mPrev)
	{
		chunk->mPrev->mNext = chunk->mNext ;
	}
	if(chunk->mNext)
	{
		chunk->mNext->mPrev = chunk->mPrev ;
	}
	removeFromHashTable(chunk) ;
	mNumOfChunks--;
	mReservedPoolSize -= chunk->getBufferSize() ;
	ll_aligned_free_16(chunk->getBuffer()) ;
}
U16 LLPrivateMemoryPool::findHashKey(const char* addr)
{
	return (((size_t)addr) / CHUNK_SIZE) % mHashFactor ;
}
LLPrivateMemoryPool::LLMemoryChunk* LLPrivateMemoryPool::findChunk(const char* addr)
{
	U16 key = findHashKey(addr) ;
	if(mChunkHashList.size() <= key)
	{
		return NULL ;
	}
	return mChunkHashList[key].findChunk(addr) ;
}
void LLPrivateMemoryPool::addToHashTable(LLMemoryChunk* chunk)
{
	static const U16 HASH_FACTORS[] = {41, 83, 193, 317, 419, 523, 719, 997, 1523, 0xFFFF};
	U16 i ;
	if(mChunkHashList.empty())
	{
		mHashFactor = HASH_FACTORS[0] ;
		rehash() ;
	}
	U16 start_key = findHashKey(chunk->getBuffer()) ;
	U16 end_key = findHashKey(chunk->getBuffer() + chunk->getBufferSize() - 1) ;
	bool need_rehash = false ;
	if(mChunkHashList[start_key].hasElement(chunk))
	{
		return;
	}
	need_rehash = mChunkHashList[start_key].add(chunk) ;
	if(start_key == end_key && !need_rehash)
	{
		return ;
	}
	if(!need_rehash)
	{
		need_rehash = mChunkHashList[end_key].add(chunk) ;
	}
	if(!need_rehash)
	{
		if(end_key < start_key)
		{
			need_rehash = fillHashTable(start_key + 1, mHashFactor, chunk) ;
			if(!need_rehash)
			{
				need_rehash = fillHashTable(0, end_key, chunk) ;
			}
		}
		else
		{
			need_rehash = fillHashTable(start_key + 1, end_key, chunk) ;
		}
	}
	if(need_rehash)
	{
		i = 0 ;
		while(HASH_FACTORS[i] <= mHashFactor) i++;
		mHashFactor = HASH_FACTORS[i] ;
		llassert_always(mHashFactor != 0xFFFF) ;
		rehash() ;
	}
}
void LLPrivateMemoryPool::removeFromHashTable(LLMemoryChunk* chunk)
{
	U16 start_key = findHashKey(chunk->getBuffer()) ;
	U16 end_key = findHashKey(chunk->getBuffer() + chunk->getBufferSize() - 1) ;
	mChunkHashList[start_key].remove(chunk) ;
	if(start_key == end_key)
	{
		return ;
	}
	mChunkHashList[end_key].remove(chunk) ;
	if(end_key < start_key)
	{
		for(U16 i = start_key + 1 ; i < mHashFactor; i++)
		{
			mChunkHashList[i].remove(chunk) ;
		}
		for(U16 i = 0 ; i < end_key; i++)
		{
			mChunkHashList[i].remove(chunk) ;
		}
	}
	else
	{
		for(U16 i = start_key + 1 ; i < end_key; i++)
		{
			mChunkHashList[i].remove(chunk) ;
		}
	}
}
void LLPrivateMemoryPool::rehash()
{
	LL_INFOS() << "new hash factor: " << mHashFactor << LL_ENDL ;
	mChunkHashList.clear() ;
	mChunkHashList.resize(mHashFactor) ;
	LLMemoryChunk* chunk ;
	for(U16 i = 0 ; i < SUPER_ALLOCATION ; i++)
	{
		chunk = mChunkList[i] ;
		while(chunk)
		{
			addToHashTable(chunk) ;
			chunk = chunk->mNext ;
		}
	}
}
bool LLPrivateMemoryPool::fillHashTable(U16 start, U16 end, LLMemoryChunk* chunk)
{
	for(U16 i = start; i < end; i++)
	{
		if(mChunkHashList[i].add(chunk))
		{
			return true ;
		}
	}
	return false ;
}
LLPrivateMemoryPool::LLMemoryChunk* LLPrivateMemoryPool::LLChunkHashElement::findChunk(const char* addr)
{
	if(mFirst && mFirst->containsAddress(addr))
	{
		return mFirst ;
	}
	else if(mSecond && mSecond->containsAddress(addr))
	{
		return mSecond ;
	}
	return NULL ;
}
bool LLPrivateMemoryPool::LLChunkHashElement::add(LLPrivateMemoryPool::LLMemoryChunk* chunk)
{
	llassert_always(!hasElement(chunk)) ;
	if(!mFirst)
	{
		mFirst = chunk ;
	}
	else if(!mSecond)
	{
		mSecond = chunk ;
	}
	else
	{
		return true ;
	}
	return false ;
}
void LLPrivateMemoryPool::LLChunkHashElement::remove(LLPrivateMemoryPool::LLMemoryChunk* chunk)
{
	if(mFirst == chunk)
	{
		mFirst = NULL ;
	}
	else if(mSecond ==chunk)
	{
		mSecond = NULL ;
	}
	else
	{
		LL_ERRS() << "This slot does not contain this chunk!" << LL_ENDL ;
	}
}
LLPrivateMemoryPoolManager* LLPrivateMemoryPoolManager::sInstance = NULL ;
BOOL LLPrivateMemoryPoolManager::sPrivatePoolEnabled = FALSE ;
std::vector<LLPrivateMemoryPool*> LLPrivateMemoryPoolManager::sDanglingPoolList ;
LLPrivateMemoryPoolManager::LLPrivateMemoryPoolManager(BOOL enabled, U32 max_pool_size)
{
	mPoolList.resize(LLPrivateMemoryPool::MAX_TYPES) ;
	for(S32 i = 0 ; i < LLPrivateMemoryPool::MAX_TYPES; i++)
	{
		mPoolList[i] = NULL ;
	}
	sPrivatePoolEnabled = enabled ;
	const U32 MAX_POOL_SIZE = 256 * 1024 * 1024 ;
	mMaxPrivatePoolSize = llmax(max_pool_size, MAX_POOL_SIZE) ;
}
LLPrivateMemoryPoolManager::~LLPrivateMemoryPoolManager()
{
#if __DEBUG_PRIVATE_MEM__
	if(!sMemAllocationTracker.empty())
	{
		LL_WARNS() << "there is potential memory leaking here. The list of not freed memory blocks are from: " <<LL_ENDL ;
		S32 k = 0 ;
		for(mem_allocation_info_t::iterator iter = sMemAllocationTracker.begin() ; iter != sMemAllocationTracker.end() ; ++iter)
		{
			LL_INFOS() << k++ << ", " << (U32)iter->first << " : " << iter->second << LL_ENDL ;
		}
		sMemAllocationTracker.clear() ;
	}
#endif
#if 0
	for(S32 i = 0 ; i < LLPrivateMemoryPool::MAX_TYPES; i++)
	{
		llassert_always(!mPoolList[i]) ;
	}
	mPoolList.clear() ;
#else
	for(S32 i = 0 ; i < LLPrivateMemoryPool::MAX_TYPES; i++)
	{
		if(mPoolList[i])
		{
			if(mPoolList[i]->isEmpty())
			{
				delete mPoolList[i] ;
			}
			else
			{
				sDanglingPoolList.push_back(mPoolList[i]) ;
			}
			mPoolList[i] = NULL ;
		}
	}
	mPoolList.clear() ;
#endif
}
void LLPrivateMemoryPoolManager::initClass(BOOL enabled, U32 max_pool_size)
{
	llassert_always(!sInstance) ;
	sInstance = new LLPrivateMemoryPoolManager(enabled, max_pool_size) ;
}
LLPrivateMemoryPoolManager* LLPrivateMemoryPoolManager::getInstance()
{
	return sInstance ;
}
void LLPrivateMemoryPoolManager::destroyClass()
{
	if(sInstance)
	{
		delete sInstance ;
		sInstance = NULL ;
	}
}
LLPrivateMemoryPool* LLPrivateMemoryPoolManager::newPool(S32 type)
{
	if(!sPrivatePoolEnabled)
	{
		return NULL ;
	}
	if(!mPoolList[type])
	{
		mPoolList[type] = new LLPrivateMemoryPool(type, mMaxPrivatePoolSize) ;
	}
	return mPoolList[type] ;
}
void LLPrivateMemoryPoolManager::deletePool(LLPrivateMemoryPool* pool)
{
	if(pool && pool->isEmpty())
	{
		mPoolList[pool->getType()] = NULL ;
		delete pool;
	}
}
void LLPrivateMemoryPoolManager::updateStatistics()
{
	mTotalReservedSize = 0 ;
	mTotalAllocatedSize = 0 ;
	for(U32 i = 0; i < mPoolList.size(); i++)
	{
		if(mPoolList[i])
		{
			mTotalReservedSize += mPoolList[i]->getTotalReservedSize() ;
			mTotalAllocatedSize += mPoolList[i]->getTotalAllocatedSize() ;
		}
	}
}
#if __DEBUG_PRIVATE_MEM__
char* LLPrivateMemoryPoolManager::allocate(LLPrivateMemoryPool* poolp, U32 size, const char* function, const int line)
{
	char* p ;
	if(!poolp)
	{
		p = (char*)ll_aligned_malloc_16(size) ;
	}
	else
	{
		p = poolp->allocate(size) ;
	}
	if(p)
	{
		char num[16] ;
		sprintf(num, " line: %d ", line) ;
		std::string str(function) ;
		str += num;
		sMemAllocationTracker[p] = str ;
	}
	return p ;
}
#else
char* LLPrivateMemoryPoolManager::allocate(LLPrivateMemoryPool* poolp, U32 size)
{
	if(poolp)
	{
		return poolp->allocate(size) ;
	}
	else
	{
		return (char*)ll_aligned_malloc_16(size) ;
	}
}
#endif
void  LLPrivateMemoryPoolManager::freeMem(LLPrivateMemoryPool* poolp, void* addr)
{
	if(!addr)
	{
		return ;
	}
#if __DEBUG_PRIVATE_MEM__
	sMemAllocationTracker.erase((char*)addr) ;
#endif
	if(poolp)
	{
		poolp->freeMem(addr) ;
	}
	else
	{
		if(!sPrivatePoolEnabled)
		{
			ll_aligned_free_16(addr) ;
		}
		else if(!sInstance)
		{
			for(S32 i = 0 ; i < (S32)sDanglingPoolList.size(); i++)
			{
				if(sDanglingPoolList[i]->findChunk((char*)addr))
				{
					sDanglingPoolList[i]->freeMem(addr) ;
					if(sDanglingPoolList[i]->isEmpty())
					{
						delete sDanglingPoolList[i] ;
						if(i < (S32)sDanglingPoolList.size() - 1)
						{
							sDanglingPoolList[i] = sDanglingPoolList[sDanglingPoolList.size() - 1] ;
						}
						sDanglingPoolList.pop_back() ;
					}
					addr = NULL ;
					break ;
				}
			}
			llassert_always(!addr) ;
		}
		else
		{
			LL_ERRS() << "private pool is used before initialized.!" << LL_ENDL ;
		}
	}
}
#if 0
LLPrivateMemoryPoolTester* LLPrivateMemoryPoolTester::sInstance = NULL ;
LLPrivateMemoryPool* LLPrivateMemoryPoolTester::sPool = NULL ;
LLPrivateMemoryPoolTester::LLPrivateMemoryPoolTester()
{
}
LLPrivateMemoryPoolTester::~LLPrivateMemoryPoolTester()
{
}
LLPrivateMemoryPoolTester* LLPrivateMemoryPoolTester::getInstance()
{
	if(!sInstance)
	{
		sInstance = ::new LLPrivateMemoryPoolTester() ;
	}
	return sInstance ;
}
void LLPrivateMemoryPoolTester::destroy()
{
	if(sInstance)
	{
		::delete sInstance ;
		sInstance = NULL ;
	}
	if(sPool)
	{
		LLPrivateMemoryPoolManager::getInstance()->deletePool(sPool) ;
		sPool = NULL ;
	}
}
void LLPrivateMemoryPoolTester::run(S32 type)
{
	if(sPool)
	{
		LLPrivateMemoryPoolManager::getInstance()->deletePool(sPool) ;
	}
	sPool = LLPrivateMemoryPoolManager::getInstance()->newPool(type) ;
	correctnessTest() ;
	performanceTest() ;
	LLPrivateMemoryPoolManager::getInstance()->deletePool(sPool) ;
	sPool = NULL ;
}
void LLPrivateMemoryPoolTester::test(U32 min_size, U32 max_size, U32 stride, U32 times,
									 bool random_deletion, bool output_statistics)
{
	U32 levels = (max_size - min_size) / stride + 1 ;
	char*** p ;
	U32 i, j ;
	U32 total_allocated_size = 0 ;
	if(!(p = ::new char**[times]) || !(*p = ::new char*[times * levels]))
	{
		LL_ERRS() << "memory initialization for p failed" << LL_ENDL ;
	}
	for(i = 0 ; i < times; i++)
	{
		p[i] = *p + i * levels ;
		for(j = 0 ; j < levels; j++)
		{
			p[i][j] = NULL ;
		}
	}
	U32 size ;
	for(i = 0 ; i < times ; i++)
	{
		for(j = 0 ; j < levels; j++)
		{
			size = min_size + j * stride ;
			p[i][j] = ALLOCATE_MEM(sPool, size) ;
			total_allocated_size+= size ;
			*(U32*)p[i][j] = i ;
			*((U32*)p[i][j] + 1) = j ;
			if(random_deletion)
			{
				S32 k = rand() % levels ;
				if(p[i][k])
				{
					llassert_always(*(U32*)p[i][k] == i && *((U32*)p[i][k] + 1) == k) ;
					FREE_MEM(sPool, p[i][k]) ;
					total_allocated_size -= min_size + k * stride ;
					p[i][k] = NULL ;
				}
			}
		}
	}
	if(output_statistics)
	{
	}
	for(i = 0 ; i < times; i++)
	{
		for(j = 0 ; j < levels; j++)
		{
			if(p[i][j])
			{
				llassert_always(*(U32*)p[i][j] == i && *((U32*)p[i][j] + 1) == j) ;
				FREE_MEM(sPool, p[i][j]) ;
				total_allocated_size -= min_size + j * stride ;
				p[i][j] = NULL ;
			}
		}
	}
	::delete[] *p ;
	::delete[] p ;
}
void LLPrivateMemoryPoolTester::testAndTime(U32 size, U32 times)
{
	LLTimer timer ;
	LL_INFOS() << " -**********************- " << LL_ENDL ;
	LL_INFOS() << "test size: " << size << " test times: " << times << LL_ENDL ;
	timer.reset() ;
	char** p = new char*[times] ;
	for(U32 i = 0 ; i < times; i++)
	{
		p[i] = ALLOCATE_MEM(sPool, size) ;
		if(!p[i])
		{
			LL_ERRS() << "allocation failed" << LL_ENDL ;
		}
	}
	for(U32 i = 0 ; i < times; i++)
	{
		FREE_MEM(sPool, p[i]) ;
		p[i] = NULL ;
	}
	LL_INFOS() << "time spent using customized memory pool: " << timer.getElapsedTimeF32() << LL_ENDL ;
	timer.reset() ;
	for(U32 i = 0 ; i < times; i++)
	{
		p[i] = ::new char[size] ;
		if(!p[i])
		{
			LL_ERRS() << "allocation failed" << LL_ENDL ;
		}
	}
	for(U32 i = 0 ; i < times; i++)
	{
		::delete[] p[i] ;
		p[i] = NULL ;
	}
	LL_INFOS() << "time spent using standard allocator/de-allocator: " << timer.getElapsedTimeF32() << LL_ENDL ;
	delete[] p;
}
void LLPrivateMemoryPoolTester::correctnessTest()
{
	char* p = ALLOCATE_MEM(sPool, 0) ;
	FREE_MEM(sPool, p) ;
	test(8, 2040, 8, 256, true, true) ;
	test(2048, 512 * 1024 - 2048, 2048, 16, true, true) ;
	test(512 * 1024, 4 * 1024 * 1024, 64 * 1024, 6, true, true) ;
}
void LLPrivateMemoryPoolTester::performanceTest()
{
	U32 test_size[3] = {768, 3* 1024, 3* 1024 * 1024};
	testAndTime(test_size[0], 8) ;
	testAndTime(test_size[1], 8) ;
	testAndTime(test_size[2], 8) ;
}
void LLPrivateMemoryPoolTester::fragmentationtest()
{
}
#endif
