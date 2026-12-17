/** 
 * @file llappviewer.cpp
 * @brief The LLAppViewer class definitions
 *
 * $LicenseInfo:firstyear=2007&license=viewergpl$
 * Second Life Viewer Source Code
 * Copyright (c) 2007-2009, Linden Research, Inc.
 * Modifications Copyright (C) 2026 - Allyn Viewer
 * 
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
#include <thread>
#include <vector>
#include "llappviewer.h"
#include "allynpresence.h"
#include "allyncrashreport.h"
#include "allynloadgovernor.h"
#include "llwindebug.h"
#include "hippogridmanager.h"
#include "hippolimits.h"
#include "llversioninfo.h"
#include "llfeaturemanager.h"
#include "lluictrlfactory.h"
#include "lltexteditor.h"
#include "llerrorcontrol.h"
#include "lleventtimer.h"
#include "llviewertexturelist.h"
#include "llgroupmgr.h"
#include "llagent.h"
#include "lleventpoll.h"
#include "llagentcamera.h"
#include "llagentwearables.h"
#include "llimprocessing.h"
#include "llwindow.h"
#include "llviewerstats.h"
#include "llmarketplacefunctions.h"
#include "llmarketplacenotifications.h"
#include "llmeshrepository.h"
#include "llmodaldialog.h"
#include "llpumpio.h"
#include "llmimetypes.h"
#include "llslurl.h"
#include "llstartup.h"
#include "llfocusmgr.h"
#include "llviewerjoystick.h"
#include "llares.h"
#include "llcurl.h"
#include "llcalc.h"
#include "llviewerwindow.h"
#include "llnavigationbar.h"
#include "llviewerdisplay.h"
#include "llviewermedia.h"
#include "llviewerparcelmedia.h"
#include "llviewermediafocus.h"
#include "llviewermessage.h"
#include "llviewerobjectlist.h"
#include "llworldmap.h"
#include "llmutelist.h"
#include "llurldispatcher.h"
#include "llurlhistory.h"
#include "statemachine/aifilepicker.h"
#include "llfirstuse.h"
#include "llrender.h"
#include "llvector4a.h"
#include "llvoicechannel.h"
#include "llcoros.h"
#include "llvoavatarself.h"
#include "llurlmatch.h"
#include "llprogressview.h"
#include "llvocache.h"
#include "llvopartgroup.h"
#include "llappearancemgr.h"
#include "llfloaterteleporthistory.h"
#include "llweb.h"
#include "llsecondlifeurls.h"
#include "llavatarrenderinfoaccountant.h"
#include "llskinningutil.h"
#include "llavatarnamecache.h"
#include "lldiriterator.h"
#include "llexperiencecache.h"
#include "llimagej2c.h"
#include "llmemory.h"
#include "llprimitive.h"
#include "llurlaction.h"
#include "llurlentry.h"
#include "llvolumemgr.h"
#include "llnotifications.h"
#include "llnotificationsutil.h"
#include <boost/bind.hpp>
#if LL_WINDOWS
	#include "llwindebug.h"
#endif
#if LL_WINDOWS
#	include <share.h>
#else
#   include <sys/file.h>
#endif
#include "llnotify.h"
#include "llviewerkeyboard.h"
#include "lllfsthread.h"
#include "llworkerthread.h"
#include "lltexturecache.h"
#include "lltexturefetch.h"
#include "llimageworker.h"
#include "aicurleasyrequeststatemachine.h"
#include "aihttptimeoutpolicy.h"
#include "llkeyframemotion.h"
#include "llworldmap.h"
#include "llhudmanager.h"
#include "lltoolmgr.h"
#include "llassetstorage.h"
#include "llpolymesh.h"
#include "llaudioengine.h"
#include "llselectmgr.h"
#include "lltrans.h"
#include "lltracker.h"
#include "llviewerparcelmgr.h"
#include "llworldmapview.h"
#include "llpostprocess.h"
#include "llwlparammanager.h"
#include "lldebugview.h"
#include "llconsole.h"
#include "llcontainerview.h"
#include "llhoverview.h"
#include "llsdserialize.h"
#include "llworld.h"
#include "llhudeffecttrail.h"
#include "llvectorperfoptions.h"
#include "llwatchdog.h"
#include "aosystem.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "floaterlocalassetbrowse.h"
#include "llsurface.h"
#include "llvotree.h"
#include "llfolderview.h"
#include "lltoolbar.h"
#include "llframestats.h"
#include "llagentpilot.h"
#include "llvovolume.h"
#include "llflexibleobject.h"
#include "llvosurfacepatch.h"
#include "llcommandlineparser.h"
#include "llfloatermemleak.h"
#include "llfloatersnapshot.h"
#include "llfloaterinventory.h"
#include "llviewercontrol.h"
#include "lleventnotifier.h"
#include "llcallbacklist.h"
#include "pipeline.h"
#include "llgesturemgr.h"
#include "llsky.h"
#include "llvlmanager.h"
#include "llviewercamera.h"
#include "lldrawpoolbump.h"
#include "llvieweraudio.h"
#include "llimview.h"
#include "llviewerthrottle.h"
#include "llparcel.h"
#include "llviewerassetstats.h"
#include "NACLantispam.h"
#include "llmainlooprepeater.h"
#include "llmacroaim.h"
#include "rlvhandler.h"
#include "llviewernetwork.h"
#include <random>
#ifdef USE_CRASHPAD
#pragma warning(disable:4265)
#include <client/crash_report_database.h>
#include <client/crashpad_client.h>
#include <client/prune_crash_reports.h>
#include <client/settings.h>
#include <client/annotation.h>
#include <fmt/format.h>
#include "llnotificationsutil.h"
#include "llversioninfo.h"
template <size_t SIZE, crashpad::Annotation::Type T = crashpad::Annotation::Type::kString>
struct crashpad_annotation : public crashpad::Annotation {
	std::array<char, SIZE> buffer;
	crashpad_annotation(const char* name) : crashpad::Annotation(T, name, buffer.data())
	{}
	void set(const std::string& src) {
		const size_t min_size = llmin(SIZE, src.size());
		memcpy(buffer.data(), src.data(), min_size);
		buffer.data()[SIZE - 1] = '\0';
		SetSize(min_size);
	}
};
#define DEFINE_CRASHPAD_ANNOTATION(name, len) \
static crashpad_annotation<len> g_crashpad_annotation_##name##_buffer("sentry[tags]["#name"]");
#define DEFINE_CRASHPAD_ANNOTATION_EXTRA(name, len) \
static crashpad_annotation<len> g_crashpad_annotation_##name##_buffer("sentry[extra]["#name"]");
#define SET_CRASHPAD_ANNOTATION_VALUE(name, value) \
g_crashpad_annotation_##name##_buffer.set(value);
#else
#define SET_CRASHPAD_ANNOTATION_VALUE(name, value)
#define DEFINE_CRASHPAD_ANNOTATION_EXTRA(name, len)
#define DEFINE_CRASHPAD_ANNOTATION(name, len)
#endif
DEFINE_CRASHPAD_ANNOTATION_EXTRA(fatal_message, 512);
DEFINE_CRASHPAD_ANNOTATION(grid_name, 64);
DEFINE_CRASHPAD_ANNOTATION(region_name, 64);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(cpu_string, 128);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(gpu_string, 128);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(gl_version, 128);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(session_duration, 32);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(startup_state, 32);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(memory_sys, 32);
DEFINE_CRASHPAD_ANNOTATION_EXTRA(memory_alloc, 32);
extern BOOL gRandomizeFramerate;
extern BOOL gPeriodicSlowFrame;
extern BOOL gDebugGL;
extern void startEngineThread(void);
extern void stopEngineThread(void);
const F32 DEFAULT_AFK_TIMEOUT = 5.f * 60.f;
F32 gSimLastTime;
F32 gSimFrames;
BOOL gShowObjectUpdates = FALSE;
S32 gLastExecDuration = -1;
BOOL gAcceptTOS = FALSE;
BOOL gAcceptCriticalMessage = FALSE;
eLastExecEvent gLastExecEvent = LAST_EXEC_NORMAL;
LLSD gDebugInfo;
U32	gFrameCount = 0;
U32 gForegroundFrameCount = 0;
LLPumpIO* gServicePump = NULL;
BOOL gPacificDaylightTime = FALSE;
U64MicrosecondsImplicit gFrameTime = 0;
F32SecondsImplicit gFrameTimeSeconds = 0.f;
F32SecondsImplicit gFrameIntervalSeconds = 0.f;
F32 gFPSClamped = 10.f;
F32 gFrameDTClamped = 0.f;
U64MicrosecondsImplicit	gStartTime = 0;
U32 gFrameStalls = 0;
const F64 FRAME_STALL_THRESHOLD = 1.0;
LLTimer gRenderStartTime;
LLFrameTimer gForegroundTime;
LLTimer gLogoutTimer;
static const F32 LOGOUT_REQUEST_TIME = 6.f;
F32 gLogoutMaxTime = LOGOUT_REQUEST_TIME;
BOOL				gDisconnected = FALSE;
LLFrameTimer	gRestoreGLTimer;
BOOL			gRestoreGL = FALSE;
BOOL				gUseWireframe = FALSE;
LLVFS* gStaticVFS = NULL;
LLMemoryInfo gSysMemory;
U64Bytes gMemoryAllocated(0);
std::string gLastVersionChannel;
LLVector3			gWindVec(3.0, 3.0, 0.0);
LLVector3			gRelativeWindVec(0.0, 0.0, 0.0);
U32		gPacketsIn = 0;
BOOL				gPrintMessagesThisFrame = FALSE;
BOOL gRandomizeFramerate = FALSE;
BOOL gPeriodicSlowFrame = FALSE;
BOOL gCrashOnStartup = FALSE;
BOOL gLLErrorActivated = FALSE;
BOOL gLogoutInProgress = FALSE;
static std::string gArgs;
const int MAX_MARKER_LENGTH = 1024;
const std::string MARKER_FILE_NAME("Allyn.exec_marker");
const std::string START_MARKER_FILE_NAME("Allyn.start_marker");;
const std::string ERROR_MARKER_FILE_NAME("Allyn.error_marker");
const std::string LLERROR_MARKER_FILE_NAME("Allyn.llerror_marker");
const std::string LOGOUT_MARKER_FILE_NAME("Allyn.logout_marker");
const std::string LOG_FILE("Allyn.log");
extern const std::string OLD_LOG_FILE("Allyn.old");
static BOOL gDoDisconnect = FALSE;
static std::string gLaunchFileOnQuit;
const char* const VIEWER_WINDOW_CLASSNAME = "Second Life";
class LLDeferredTaskList: public LLSingleton<LLDeferredTaskList>
{
	LOG_CLASS(LLDeferredTaskList);
	friend class LLAppViewer;
	typedef boost::signals2::signal<void()> signal_t;
	void addTask(const signal_t::slot_type& cb)
	{
		mSignal.connect(cb);
	}
	void run()
	{
		if (!mSignal.empty())
		{
			mSignal();
			mSignal.disconnect_all_slots();
		}
	}
	signal_t mSignal;
};
static std::set<std::string> default_trans_args;
void init_default_trans_args()
{
	default_trans_args.insert("SECOND_LIFE");
	default_trans_args.insert("APP_NAME");
	default_trans_args.insert("SHORT_APP_NAME");
	default_trans_args.insert("CAPITALIZED_APP_NAME");
	default_trans_args.insert("APP_SITE");
	default_trans_args.insert("SECOND_LIFE_GRID");
	default_trans_args.insert("SUPPORT_SITE");
	default_trans_args.insert("CURRENCY");
	default_trans_args.insert("GRID_OWNER");
}
const char *VFS_DATA_FILE_BASE = "data.db2.x.";
const char *VFS_INDEX_FILE_BASE = "index.db2.x.";
static std::string s_instance_vfs_data;
static std::string s_instance_vfs_index;
static void removeInstanceVfsFiles()
{
	if (!s_instance_vfs_data.empty())
	{
		LLFile::remove(s_instance_vfs_data);
		s_instance_vfs_data.clear();
	}
	if (!s_instance_vfs_index.empty())
	{
		LLFile::remove(s_instance_vfs_index);
		s_instance_vfs_index.clear();
	}
}
std::string gWindowTitle;
std::string gLoginPage;
std::vector<std::string> gLoginURIs;
static std::string gHelperURI;
LLAppViewer::LLUpdaterInfo *LLAppViewer::sUpdaterInfo = NULL ;
static const F32 METRICS_INTERVAL_DEFAULT = 600.0;
static const F32 METRICS_INTERVAL_QA = 30.0;
static F32 app_metrics_interval = METRICS_INTERVAL_DEFAULT;
static bool app_metrics_qa_mode = false;
void idle_afk_check()
{
	static const LLCachedControl<bool> allow_idk_afk("AllowIdleAFK");
	static const LLCachedControl<F32> afk_timeout("AFKTimeout",0.f);
#ifdef RLV_EXTENSION_CMD_ALLOWIDLE
	if ( (allow_idk_afk || gRlvHandler.hasBehaviour(RLV_BHVR_ALLOWIDLE)) &&
		 (gAwayTriggerTimer.getElapsedTimeF32() > afk_timeout) && (afk_timeout > 0))
#else
	if (allow_idk_afk && (gAwayTriggerTimer.getElapsedTimeF32() > afk_timeout) && (afk_timeout > 0))
#endif
	{
		gAgent.setAFK();
	}
}
static void ui_audio_callback(const LLUUID& uuid)
{
	if (gAudiop)
	{
		gAudiop->triggerSound(uuid, gAgent.getID(), 1.0f, LLAudioEngine::AUDIO_TYPE_UI);
	}
}
static void settings_to_globals()
{
	LLBUTTON_H_PAD		= gSavedSettings.getS32("ButtonHPad");
	LLBUTTON_V_PAD		= gSavedSettings.getS32("ButtonVPad");
	BTN_HEIGHT_SMALL	= gSavedSettings.getS32("ButtonHeightSmall");
	BTN_HEIGHT			= gSavedSettings.getS32("ButtonHeight");
	extern S32 MENU_BAR_HEIGHT;
	MENU_BAR_HEIGHT		= gSavedSettings.getS32("MenuBarHeight");
	extern S32 STATUS_BAR_HEIGHT;
	STATUS_BAR_HEIGHT	= gSavedSettings.getS32("StatusBarHeight");
	extern S32 NAV_BAR_HEIGHT;
	NAV_BAR_HEIGHT		= gSavedSettings.getS32("NavigationBarHeight");
	if (NAV_BAR_HEIGHT <= 0)
	{
		NAV_BAR_HEIGHT = 29;
	}
	LLCOMBOBOX_HEIGHT	= BTN_HEIGHT - 2;
	LLCOMBOBOX_WIDTH	= 128;
	LLSurface::setTextureSize(gSavedSettings.getU32("RegionTextureSize"));
	LLRender::sGLCoreProfile = LLGLSLShader::sNoFixedFunction = gSavedSettings.getBOOL("RenderGLCoreProfile");
	LLImageGL::sGlobalUseAnisotropic	= gSavedSettings.getBOOL("RenderAnisotropic");
	LLImageGL::sCompressTextures		= gSavedSettings.getBOOL("RenderCompressTextures");
	LLVOVolume::sLODFactor				= gSavedSettings.getF32("RenderVolumeLODFactor");
	LLVOVolume::sDistanceFactor			= 1.f-LLVOVolume::sLODFactor * 0.1f;
	LLVolumeImplFlexible::sUpdateFactor = gSavedSettings.getF32("RenderFlexTimeFactor");
	LLVOTree::sTreeFactor				= gSavedSettings.getF32("RenderTreeLODFactor");
	LLVOAvatar::sLODFactor				= gSavedSettings.getF32("RenderAvatarLODFactor");
	LLVOAvatar::sPhysicsLODFactor		= gSavedSettings.getF32("RenderAvatarPhysicsLODFactor");
	LLVOAvatar::sMaxVisible				= gSavedSettings.getS32("RenderAvatarMaxVisible");
	LLVOAvatar::sVisibleInFirstPerson	= gSavedSettings.getBOOL("FirstPersonAvatarVisible");
	LLFolderView::sAutoOpenTime			= llmax(0.25f, gSavedSettings.getF32("FolderAutoOpenDelay"));
	LLToolBar::sInventoryAutoOpenTime	= gSavedSettings.getF32("InventoryAutoOpenDelay");
	LLSelectMgr::sRectSelectInclusive	= gSavedSettings.getBOOL("RectangleSelectInclusive");
	LLSelectMgr::sRenderHiddenSelections = gSavedSettings.getBOOL("RenderHiddenSelections");
	LLSelectMgr::sRenderLightRadius = gSavedSettings.getBOOL("RenderLightRadius");
	gFrameStats.setTrackStats(gSavedSettings.getBOOL("StatsSessionTrackFrameStats"));
	gAgentPilot.mNumRuns		= gSavedSettings.getS32("StatsNumRuns");
	gAgentPilot.mQuitAfterRuns	= gSavedSettings.getBOOL("StatsQuitAfterRuns");
	gAgent.setHideGroupTitle(gSavedSettings.getBOOL("RenderHideGroupTitle"));
	gDebugWindowProc = gSavedSettings.getBOOL("DebugWindowProc");
	gShowObjectUpdates = gSavedSettings.getBOOL("ShowObjectUpdates");
	LLWorldMapView::sMapScale =  llmax(.1f,gSavedSettings.getF32("MapScale"));
	LLHoverView::sShowHoverTips = gSavedSettings.getBOOL("ShowHoverTips");
}
static void settings_modify()
{
	bool can_defer = LLFeatureManager::getInstance()->isFeatureAvailable("RenderDeferred");
	LLRenderTarget::sUseFBO				= gSavedSettings.getBOOL("RenderUseFBO") || (gSavedSettings.getBOOL("RenderDeferred") && can_defer);
	LLVOAvatar::sUseImpostors			= gSavedSettings.getBOOL("RenderUseImpostors");
	LLVOSurfacePatch::sLODFactor		= gSavedSettings.getF32("RenderTerrainLODFactor");
	LLVOSurfacePatch::sLODFactor *= LLVOSurfacePatch::sLODFactor;
	gDebugGL = gSavedSettings.getBOOL("RenderDebugGL") || gDebugSession;
	gDebugPipeline = gSavedSettings.getBOOL("RenderDebugPipeline");
	gAuditTexture = gSavedSettings.getBOOL("AuditTexture");
}
bool LLAppViewer::initSLURLHandler()
{
	return false;
}
bool LLAppViewer::sendURLToOtherInstance(const std::string& url)
{
	return false;
}
LLAppViewer* LLAppViewer::sInstance = NULL;
const std::string LLAppViewer::sGlobalSettingsName = "Global";
const std::string LLAppViewer::sPerAccountSettingsName = "PerAccount";
LLTextureCache* LLAppViewer::sTextureCache = NULL;
LLImageDecodeThread* LLAppViewer::sImageDecodeThread = NULL;
LLTextureFetch* LLAppViewer::sTextureFetch = NULL;
LLAppViewer::LLAppViewer() :
	mMarkerFile(),
	mLogoutMarkerFile(),
	mReportedCrash(false),
	mNumSessions(0),
	mPurgeCache(false),
	mPurgeOnExit(false),
	mSecondInstance(false),
	mInventoryCachePersisted(false),
	mSavedFinalSnapshot(false),
	mQuitRequested(false),
	mLogoutRequestSent(false),
	mMainloopTimeout(NULL),
	mAgentRegionLastAlive(false)
{
	if(nullptr != sInstance)
	{
		LL_ERRS() << "Oh no! An instance of LLAppViewer already exists! LLAppViewer is sort of like a singleton." << LL_ENDL;
	}
	{
		std::string newview_path;
		const auto& exe_dir = gDirUtilp->getExecutableDir();
		auto build_dir_pos = exe_dir.rfind("build-");
		if (build_dir_pos != std::string::npos)
		{
			newview_path = gDirUtilp->add(gDirUtilp->add(exe_dir.substr(0, build_dir_pos), "indra"), "newview");
			if (LLFile::isdir(newview_path))
				LL_INFOS() << "Running in dev checkout with newview " << newview_path << LL_ENDL;
			else newview_path.clear();
		}
		gDirUtilp->initAppDirs("AllynViewer", newview_path);
	}
	AllynCrashReport::registrarInicio("app:dirs");
	sInstance = this;
	initLoggingAndGetLastDuration();
	processMarkerFiles();
	AllynCrashReport::prepararSessao(mSecondInstance);
#if !defined(USE_CRASHPAD)
	std::string logdir = gDirUtilp->getExpandedFilename(LL_PATH_DUMP, "");
	setDebugFileNames(logdir);
#endif
}
LLAppViewer::~LLAppViewer()
{
	destroyMainloopTimeout();
	removeMarkerFiles();
	removeInstanceVfsFiles();
}
class LLUITranslationBridge : public LLTranslationBridge
{
public:
	std::string getString(const std::string &xml_desc) override
	{
		return LLTrans::getString(xml_desc);
	}
};
void load_default_bindings(bool zqsd)
{
	gViewerKeyboard.unloadBindings();
	const std::string key_bindings_file(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, zqsd ? "keysZQSD.xml" : "keys.xml"));
	if (!gDirUtilp->fileExists(key_bindings_file) || !gViewerKeyboard.loadBindingsXML(key_bindings_file))
	{
		const std::string key_bindings_file(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, zqsd ? "keysZQSD.ini" : "keys.ini"));
		if (!gViewerKeyboard.loadBindings(key_bindings_file))
		{
			LL_ERRS("InitInfo") << "Unable to open " << key_bindings_file << LL_ENDL;
		}
	}
	std::string custom_keys(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "custom_keys.xml"));
	if (!gDirUtilp->fileExists(custom_keys) || !gViewerKeyboard.loadBindingsXML(custom_keys))
	{
		custom_keys = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "custom_keys.ini");
		if (gDirUtilp->fileExists(custom_keys))
			gViewerKeyboard.loadBindings(custom_keys);
	}
}
#ifdef USE_CRASHPAD
base::FilePath databasePath()
{
	std::string crashpad_path = gDirUtilp->getExpandedFilename(LL_PATH_LOGS, "crashpad");
	return base::FilePath(ll_convert_string_to_wide(crashpad_path));
}
static void handleCrashSubmitBehaviorChanged(LLControlVariable*, const LLSD& val)
{
	if (auto db = crashpad::CrashReportDatabase::Initialize(databasePath()))
	{
		if (auto settings = db->GetSettings())
		{
			settings->SetUploadsEnabled(val.asBoolean());
		}
	}
}
static void configureCrashUploads()
{
	auto database = databasePath();
	auto db = crashpad::CrashReportDatabase::InitializeWithoutCreating(database);
	if (!db) return;
	auto settings = db->GetSettings();
	if (!settings) return;
	auto control = gSavedSettings.getControl("CrashSubmitBehavior");
	control->getSignal()->connect(handleCrashSubmitBehaviorChanged);
	if (control->get().asInteger() == -1)
	{
		LLNotificationsUtil::add("SubmitCrashReports", LLSD(), LLSD(), [control](const LLSD& p, const LLSD& f) {
			control->set(!LLNotificationsUtil::getSelectedOption(p, f));
			});
	}
	if (!settings->SetUploadsEnabled(control->get().asInteger() == 1))
	{
		LL_WARNS() << "Failed to set enable upload of crash database." << LL_ENDL;
	}
}
#endif
void LLAppViewer::initCrashReporting()
{
#ifdef USE_CRASHPAD
	std::string handler_path = gDirUtilp->getExpandedFilename(LL_PATH_EXECUTABLE, "crashpad_handler.exe");
	if (!gDirUtilp->fileExists(handler_path))
	{
		LL_ERRS() << "Failed to initialize crashpad due to missing handler executable." << LL_ENDL;
		return;
	}
	base::FilePath handler(ll_convert_string_to_wide(handler_path));
	auto database = databasePath();
	std::string url(CRASHPAD_URL);
	std::map<std::string, std::string> annotations;
#if 0
	unsigned char node_id[6];
	if (LLUUID::getNodeID(node_id) > 0)
	{
		char md5str[MD5HEX_STR_SIZE] = { 0 };
		LLMD5 hashed_unique_id;
		hashed_unique_id.update(node_id, 6);
		hashed_unique_id.finalize();
		hashed_unique_id.hex_digest((char*)md5str);
		annotations.emplace("sentry[contexts][app][device_app_hash]", std::string(md5str));
	}
#endif
	annotations.emplace("sentry[contexts][app][app_name]", LLVersionInfo::getChannel());
	annotations.emplace("sentry[contexts][app][app_version]", LLVersionInfo::getVersion());
	annotations.emplace("sentry[contexts][app][app_build]", LLVersionInfo::getChannelAndVersion());
	annotations.emplace("sentry[release]", LLVersionInfo::getChannelAndVersion());
	annotations.emplace("sentry[tags][second_instance]", fmt::to_string(isSecondInstance()));
	annotations.emplace("sentry[tags][bitness]",
#if defined(_WIN64) || defined(__x86_64__)
		"64"
#else
		"32"
#endif
	);
	std::vector<std::string> arguments;
	arguments.push_back("--no-rate-limit");
	arguments.push_back("--monitor-self");
	if (isSecondInstance())
	{
		arguments.push_back("--no-periodic-tasks");
	}
	else
	{
		auto db = crashpad::CrashReportDatabase::Initialize(database);
		if (db == nullptr)
		{
			LL_WARNS() << "Failed to initialize crashpad database at path: " << wstring_to_utf8str(database.value()) << LL_ENDL;
			return;
		}
		auto prune_condition = crashpad::PruneCondition::GetDefault();
		if (prune_condition != nullptr)
		{
			auto ret = crashpad::PruneCrashReportDatabase(db.get(), prune_condition.get());
			LL_INFOS() << "Pruned " << ret << " reports from the crashpad database." << LL_ENDL;
		}
	}
	crashpad::CrashpadClient client;
	bool success = client.StartHandler(
		handler,
		database,
		database,
		url,
		annotations,
		arguments,
		true,
		false
	);
	if (success)
		LL_INFOS() << "Crashpad init success" << LL_ENDL;
	else
		LL_WARNS() << "FAILED TO INITIALIZE CRASHPAD" << LL_ENDL;
#endif
}
static void doJoystickInit()
{
	__try {
		LLViewerJoystick::getInstance()->init(false);
	} __except(EXCEPTION_EXECUTE_HANDLER) {
	}
}
static void safeJoystickInit()
{
	if (gGLManager.mIsATI)
	{
		LL_INFOS("InitInfo") << "Skipping joystick init on AMD GPU (driver heap corruption issue)" << LL_ENDL;
		return;
	}
	doJoystickInit();
}
bool LLAppViewer::init()
{
	AllynCrashReport::registrarInicio("init:inicio");
#ifdef USE_CRASHPAD
	initCrashReporting();
#endif
	writeDebugInfo();
	AICurlInterface::initCurl();
	setupErrorHandling();
	LLWinDebug::init();
	{
		auto fn = boost::bind<bool>([](const LLSD& stateInfo) -> bool {
			SET_CRASHPAD_ANNOTATION_VALUE(startup_state, stateInfo["str"].asString());
			return false;
			}, _1);
		LLStartUp::getStateEventPump().listen<::LLEventListener>("LLAppViewer", fn);
	}
	LLFastTimer::reset();
	LLTranslationBridge::ptr_t trans = std::make_shared<LLUITranslationBridge>();
	LLWearableType::initClass(trans);
	LLFrameTimer::global_initialization();
	LLVector4a::initClass();
	LLVOPartGroup::initClass();
	gDirUtilp->setSkinFolder("default", "en-us");
	init_default_trans_args();
	if (!initConfiguration())
		return false;
	LL_INFOS("InitInfo") << "Configuration initialized." << LL_ENDL ;
	LLSkinningUtil::initClass();
	initMaxHeapSize() ;
	LLPrivateMemoryPoolManager::initClass((BOOL)gSavedSettings.getBOOL("MemoryPrivatePoolEnabled"), (U32)gSavedSettings.getU32("MemoryPrivatePoolSize")) ;
	AIEngine::setMaxCount(gSavedSettings.getU32("StateMachineMaxTime"));
	{
		AIHTTPTimeoutPolicy policy_tmp(
			"CurlTimeout* Debug Settings",
			gSavedSettings.getU32("CurlTimeoutDNSLookup"),
			gSavedSettings.getU32("CurlTimeoutConnect"),
			gSavedSettings.getU32("CurlTimeoutReplyDelay"),
			gSavedSettings.getU32("CurlTimeoutLowSpeedTime"),
			gSavedSettings.getU32("CurlTimeoutLowSpeedLimit"),
			gSavedSettings.getU32("CurlTimeoutMaxTransaction"),
			gSavedSettings.getU32("CurlTimeoutMaxTotalDelay")
			);
		AIHTTPTimeoutPolicy::setDefaultCurlTimeout(policy_tmp);
	}
	mAlloc.setProfilingEnabled(gSavedSettings.getBOOL("MemProfiling"));
	{
		if (gSavedSettings.getBOOL("QAModeMetrics"))
		{
			app_metrics_qa_mode = true;
			app_metrics_interval = METRICS_INTERVAL_QA;
		}
		LLViewerAssetStatsFF::init();
	}
	initThreads();
	LL_INFOS("InitInfo") << "Threads initialized." << LL_ENDL ;
	for(auto& colors_base_filename : gDirUtilp->findSkinnedFilenames(LLDir::SKINBASE, "colors_base.xml", LLDir::ALL_SKINS))
	{
		LL_DEBUGS("InitInfo") << "Loading colors from " << colors_base_filename << LL_ENDL;
		gColors.loadFromFileLegacy(colors_base_filename, FALSE, TYPE_COL4U);
	}
	for (auto& colors_base_filename : gDirUtilp->findSkinnedFilenames(LLDir::SKINBASE, "colors.xml", LLDir::ALL_SKINS))
	{
		gColors.loadFromFileLegacy(colors_base_filename, FALSE, TYPE_COL4U);
		LL_DEBUGS("InitInfo") << "Loading user colors from " << colors_base_filename << LL_ENDL;
		if (gColors.loadFromFileLegacy(colors_base_filename, FALSE, TYPE_COL4U) == 0)
		{
			LL_DEBUGS("InitInfo") << "Cannot load user colors from " << colors_base_filename << LL_ENDL;
		}
	}
	LLUI::initClass(&gSavedSettings,
		&gSavedPerAccountSettings,
		&gSavedSettings,
		&gColors,
		LLUIImageList::getInstance(),
		ui_audio_callback,
		&LLUI::getScaleFactor());
	LL_INFOS("InitInfo") << "UI initialized." << LL_ENDL ;
	gDirUtilp->setSkinFolder(gDirUtilp->getSkinFolder(), LLUI::getLanguage());
	LLUICtrlFactory::getInstance()->setupPaths();
	LLTrans::parseStrings("strings.xml", default_trans_args);
	LLNotifications::instance().createDefaultChannels();
	LL_INFOS("InitInfo") << "Notifications initialized." << LL_ENDL ;
#ifdef USE_CRASHPAD
	configureCrashUploads();
#endif
	writeSystemInfo();
	LL_INFOS("InitInfo") << "J2C Engine is: " << LLImageJ2C::getEngineInfo() << LL_ENDL;
	LL_INFOS("InitInfo") << "libcurl version is: " << LLCurl::getVersionString() << LL_ENDL;
#if TEST_CACHED_CONTROL
	test_cached_control();
#endif
	mNumSessions = gSavedSettings.getS32("NumSessions");
	mNumSessions++;
	gSavedSettings.setS32("NumSessions", mNumSessions);
	gSavedSettings.setString("HelpLastVisitedURL",gSavedSettings.getString("HelpHomeURL"));
	if (gSavedSettings.getBOOL("VerboseLogs"))
	{
		LLError::setPrintLocation(true);
	}
	LLWeb::initClass();
	LLUrlAction::setOpenURLCallback(boost::bind(&LLWeb::loadURL, _1, LLStringUtil::null, LLStringUtil::null));
	LLUrlAction::setOpenURLInternalCallback(boost::bind(&LLWeb::loadURLInternal, _1, LLStringUtil::null, LLStringUtil::null));
	LLUrlAction::setOpenURLExternalCallback(boost::bind(&LLWeb::loadURLExternal, _1, true, LLStringUtil::null));
	LLUrlAction::setExecuteSLURLCallback(&LLURLDispatcher::dispatchFromTextEditor);
	LL_INFOS("InitInfo") << "UI initialization is done." << LL_ENDL ;
	LLFloater::initClass();
	LLToolMgr::getInstance();
	LLGroupMgr::parseRoleActions("role_actions.xml");
	LLAgent::parseTeleportMessages("teleport_strings.xml");
	std::string mime_types_name;
	mime_types_name = "mime_types_windows.xml";
	LLMIMETypes::parseMIMETypes( mime_types_name );
	settings_to_globals();
	settings_setup_listeners();
	settings_modify();
	mSerialNumber = generateSerialNumber();
	initSLURLHandler();
	if(false == initHardwareTest())
	{
		return false;
	}
	LL_INFOS("InitInfo") << "Hardware test initialization done." << LL_ENDL ;
	LLUUID::getNodeID(gMACAddress);
#if LL_WINDOWS && LL_RELEASE_FOR_DOWNLOAD && LL_USE_SMARTHEAP
	MemSetErrorHandler(first_mem_error_handler);
#endif
	if (!initCache())
	{
		LL_WARNS("InitInfo") << "Failed to init cache" << LL_ENDL;
		std::ostringstream msg;
		msg << LLTrans::getString("MBUnableToAccessFile");
		OSMessageBox(msg.str(),LLStringUtil::null,OSMB_OK);
		AllynCrashReport::descartarSessaoLimpa();
		removeMarkerFiles();
		return false;
	}
	LL_INFOS("InitInfo") << "Cache initialization is done." << LL_ENDL ;
	AllynCrashReport::registrarInicio("init:cache");
	LLMainLoopRepeater::instance().start();
	gGLActive = TRUE;
	initWindow();
	LL_INFOS("InitInfo") << "Window is initialized." << LL_ENDL ;
	AllynCrashReport::registrarInicio("init:janela");
	LLCubeMap::sUseCubeMaps = LLFeatureManager::getInstance()->isFeatureAvailable("RenderCubeMap");
	LLInitClassList::instance().fireCallbacks();
	LLFolderViewItem::initClass();
	gGLManager.getGLInfo(gDebugInfo);
	gGLManager.printGLInfoString();
	writeDebugInfo();
	load_default_bindings(gSavedSettings.getBOOL("LiruUseZQSDKeys"));
	if (!gGLManager.mHasRequirements)
	{
		std::string msg = LLNotificationTemplates::instance().getGlobalString("UnsupportedGLRequirements");
		LLStringUtil::format(msg,LLTrans::getDefaultArgs());
		OSMessageBox(
			msg,
			LLStringUtil::null,
			OSMB_OK);
		return false;
	}
	if (!gSysCPU.hasSSE2())
	{
		std::string msg = LLNotificationTemplates::instance().getGlobalString("UnsupportedCPUSSE2");
		LLStringUtil::format(msg,LLTrans::getDefaultArgs());
		OSMessageBox(
			msg,
			LLStringUtil::null,
			OSMB_OK);
		return false;
	}
	if(!gSavedSettings.getBOOL("AlertedUnsupportedHardware"))
	{
		bool unsupported = false;
		LLSD args;
		std::string minSpecs;
		std::stringstream minCPUString(LLNotificationTemplates::instance().getGlobalString("UnsupportedCPUAmount"));
		S32 minCPU = 0;
		minCPUString >> minCPU;
		std::stringstream minRAMString(LLNotificationTemplates::instance().getGlobalString("UnsupportedRAMAmount"));
		U64Bytes minRAM;
		minRAMString >> minRAM;
		if(!LLFeatureManager::getInstance()->isGPUSupported() && LLFeatureManager::getInstance()->getGPUClass() != GPU_CLASS_UNKNOWN)
		{
			minSpecs += LLNotificationTemplates::instance().getGlobalString("UnsupportedGPU");
			minSpecs += "\n";
			unsupported = true;
		}
		if(gSysCPU.getMHz() < minCPU)
		{
			minSpecs += LLNotificationTemplates::instance().getGlobalString("UnsupportedCPU");
			minSpecs += "\n";
			unsupported = true;
		}
		if(gSysMemory.getPhysicalMemoryKB() < minRAM)
		{
			minSpecs += LLNotificationTemplates::instance().getGlobalString("UnsupportedRAM");
			minSpecs += "\n";
			unsupported = true;
		}
		if (LLFeatureManager::getInstance()->getGPUClass() == GPU_CLASS_UNKNOWN)
		{
			LLNotificationsUtil::add("UnknownGPU");
		}
		if(unsupported)
		{
			if(!gSavedSettings.controlExists("WarnUnsupportedHardware")
				|| gSavedSettings.getBOOL("WarnUnsupportedHardware"))
			{
				args["MINSPECS"] = minSpecs;
				LLNotificationsUtil::add("UnsupportedHardware", args );
			}
		}
	}
	gDebugInfo["GraphicsCard"] = LLFeatureManager::getInstance()->getGPUString();
	writeDebugInfo();
	gSavedSettings.setString("LastRunVersion",
							 LLVersionInfo::getChannelAndVersion());
	gSimLastTime = gRenderStartTime.getElapsedTimeF32();
	gSimFrames = (F32)gFrameCount;
	safeJoystickInit();
	LLWLParamManager::instance().initHack();
	LLEnvManagerNew::instance().usePrefs();
	gGLActive = FALSE;
	LLViewerMedia::initClass();
	LL_INFOS("InitInfo") << "Viewer media initialized." << LL_ENDL ;
	writeDebugInfo();
	return true;
}
void LLAppViewer::initMaxHeapSize()
{
	F32Gigabytes max_heap_size_gb = (F32Gigabytes)gSavedSettings.getF32("MaxHeapSize") ;
	BOOL enable_mem_failure_prevention = gSavedSettings.getBOOL("MemoryFailurePreventionEnabled") ;
#if LL_WINDOWS
	LLMemory::refreshActiveInstanceCount();
	const int instances = llmax(1, LLMemory::getActiveInstanceCount());
	if (instances > 1)
	{
		MEMORYSTATUSEX memstat;
		memstat.dwLength = sizeof(memstat);
		if (GlobalMemoryStatusEx(&memstat) && memstat.ullTotalPhys > 0)
		{
			const F32 fair_gb = (F32)((double)(memstat.ullTotalPhys * 3ULL / 4ULL)
				/ (double)instances
				/ (1024.0 * 1024.0 * 1024.0));
			if (fair_gb > 0.5f)
			{
				max_heap_size_gb = llmin(max_heap_size_gb, (F32Gigabytes)fair_gb);
			}
		}
	}
#endif
	LLMemory::initMaxHeapSizeGB(max_heap_size_gb, enable_mem_failure_prevention) ;
}
void LLAppViewer::checkMemory()
{
	const static F32 MEMORY_CHECK_INTERVAL = 1.0f ;
	if(MEMORY_CHECK_INTERVAL > mMemCheckTimer.getElapsedTimeF32())
	{
		return ;
	}
	mMemCheckTimer.reset() ;
	LLMemory::refreshActiveInstanceCount();
	LLMemory::updateCommitPressure();
	const F32 mem_scale = LLMemory::getMemoryPressureScale();
	if (LLMemory::hasValidCommitSample())
	{
		U64 sys_limit = LLMemory::getSystemCommitLimit();
		U64 sys_total = LLMemory::getSystemCommitTotal();
		U64 proc_headroom = LLMemory::getProcessHeadroom();
		U64 self_private = LLMemory::getSelfCommitPrivate();
		U64 self_pagefile = LLMemory::getSelfCommitPagefile();
		U64 self_ws = LLMemory::getSelfWorkingSet();
		U32 page_kb = LLMemory::getPageSizeKB();
		int my_slot = LLMemory::getInstanceSlot();
		int active_count = LLMemory::getActiveInstanceCount();
		LL_INFOS("AppInit") << "[MemPressure] Commit sample: sys_limit=" << (sys_limit >> 20) << "MB"
			<< " sys_total=" << (sys_total >> 20) << "MB"
			<< " sys_used=" << ((sys_limit > sys_total) ? ((sys_limit - sys_total) >> 20) : 0) << "MB free"
			<< " proc_headroom=" << (proc_headroom >> 20) << "MB"
			<< " self_private=" << (self_private >> 20) << "MB"
			<< " self_pagefile=" << (self_pagefile >> 20) << "MB"
			<< " self_ws=" << (self_ws >> 20) << "MB"
			<< " page=" << page_kb << "KB"
			<< " slot=" << my_slot
			<< " active=" << active_count
			<< " scale=" << mem_scale
			<< LL_ENDL;
	}
	static bool texmem_scaled = false;
	bool low_phys = false;
#if LL_WINDOWS
	MEMORYSTATUSEX memstat;
	memstat.dwLength = sizeof(memstat);
	if (GlobalMemoryStatusEx(&memstat))
	{
		low_phys = memstat.ullAvailPhys < (384ULL << 20);
	}
#endif
	{
		const S64 raw_now = *AIAccess<S64>(LLImageRaw::sGlobalRawMemory);
		const S64 raw_limit = AllynLoad::state().raw_limit.load();
		if (raw_now > raw_limit + (raw_limit / 2))
		{
			gTextureList.allynEmergencyMemoryPurge();
		}
	}
	if (mem_scale <= 0.45f || low_phys)
	{
		if (!texmem_scaled)
		{
			gTextureList.updateMaxResidentTexMem(S32Megabytes(-1));
			texmem_scaled = true;
		}
		gTextureList.allynEmergencyMemoryPurge();
	}
	else if (texmem_scaled && mem_scale >= 0.7f && !low_phys)
	{
		gTextureList.updateMaxResidentTexMem(S32Megabytes(-1));
		texmem_scaled = false;
	}
	if (gGLManager.mDebugGPU)
	{
		LLMemory::updateMemoryInfo() ;
		if (LLMemory::isMemoryPoolLow())
		{
			LLMemory::logMemoryInfo() ;
		}
	}
}
static LLTrace::BlockTimerStatHandle FTM_MESSAGES("System Messages");
static LLTrace::BlockTimerStatHandle FTM_SLEEP("Sleep");
static LLTrace::BlockTimerStatHandle FTM_YIELD("Yield");
static LLTrace::BlockTimerStatHandle FTM_TEXTURE_CACHE("Texture Cache");
static LLTrace::BlockTimerStatHandle FTM_DECODE("Image Decode");
static LLTrace::BlockTimerStatHandle FTM_VFS("VFS Thread");
static LLTrace::BlockTimerStatHandle FTM_LFS("LFS Thread");
static LLTrace::BlockTimerStatHandle FTM_PAUSE_THREADS("Pause Threads");
static LLTrace::BlockTimerStatHandle FTM_IDLE("Idle");
static LLTrace::BlockTimerStatHandle FTM_PUMP("Pump");
static LLTrace::BlockTimerStatHandle FTM_PUMP_ARES("Ares");
static LLTrace::BlockTimerStatHandle FTM_PUMP_SERVICE("Service");
static LLTrace::BlockTimerStatHandle FTM_SERVICE_CALLBACK("Callback");
static LLTrace::BlockTimerStatHandle FTM_AGENT_AUTOPILOT("Autopilot");
static LLTrace::BlockTimerStatHandle FTM_AGENT_UPDATE("Update");
static LLTrace::BlockTimerStatHandle FTM_STATEMACHINE("State Machine");
#if LL_WINDOWS
// Background pacing helpers. Read the real window state from Windows instead
// of waiting for the main loop to dispatch WM_SETFOCUS/WM_SIZE, so a sleeping
// background viewer resumes as soon as the user brings it back.
static HWND allynMainWindowHandle()
{
	if (!gViewerWindow)
	{
		return NULL;
	}
	return (HWND)gViewerWindow->getPlatformWindow();
}
static bool allynViewerHidden()
{
	if (!gViewerWindow || gNoRender)
	{
		return true;
	}
	LLWindow* window = gViewerWindow->getWindow();
	if (!window || !window->getVisible())
	{
		return true;
	}
	HWND hwnd = allynMainWindowHandle();
	return hwnd ? IsIconic(hwnd) != FALSE : window->getMinimized();
}
static bool allynViewerForeground()
{
	HWND hwnd = allynMainWindowHandle();
	if (!hwnd)
	{
		return gFocusMgr.getAppHasFocus();
	}
	HWND foreground = GetForegroundWindow();
	if (!foreground)
	{
		return false;
	}
	// GA_ROOTOWNER also recognizes owned native dialogs (file pickers) as ours.
	return GetAncestor(foreground, GA_ROOTOWNER) == hwnd;
}
#else
static bool allynViewerHidden()
{
	if (!gViewerWindow || gNoRender)
	{
		return true;
	}
	LLWindow* window = gViewerWindow->getWindow();
	return !window || !window->getVisible() || window->getMinimized();
}
static bool allynViewerForeground()
{
	return gFocusMgr.getAppHasFocus();
}
#endif
bool LLAppViewer::mainLoop()
{
	mMainloopTimeout = new LLWatchdogTimeout();
	gServicePump = new LLPumpIO;
	LLCurl::setCAFile(gDirUtilp->getCAFile());
	AllynCrashReport::enviarSePendente();
	LLVoiceChannel::initClass();
	LLVoiceClient::getInstance()->init(gServicePump);
	LLTimer frameTimer,idleTimer,periodicRenderingTimer;
	LLTimer debugTime;
	LLFrameTimer memCheckTimer;
	LLViewerJoystick* joystick(LLViewerJoystick::getInstance());
	joystick->setNeedsReset(true);
	LLEventPump& mainloop(LLEventPumps::instance().obtain("mainloop"));
	if (gSavedSettings.getBOOL("CheckForGridUpdates"))
		gHippoGridManager->parseUrl();
	LLSD newFrame;
	BOOL restore_rendering_masks = FALSE;
	try
	{
		while (!LLApp::isExiting())
		{
			LLFastTimer::nextFrame();
			LL_CLEAR_CALLSTACKS();
#ifdef USE_CRASHPAD
			SET_CRASHPAD_ANNOTATION_VALUE(session_duration, fmt::to_string(LLFrameTimer::getElapsedSeconds()));
			SET_CRASHPAD_ANNOTATION_VALUE(memory_alloc, fmt::to_string((LLMemory::getCurrentRSS() >> 10)/1000.f));
#endif
			checkMemory() ;
#if LL_WINDOWS
			{
				static LLCachedControl<bool> focus_priority(gSavedSettings, "AllynFocusPriority", false);
				static bool prio_set = false;
				static bool prio_focus = true;
				const bool has_focus = gFocusMgr.getAppHasFocus();
				const bool starting = LLStartUp::getStartupState() < STATE_STARTED;
				if (focus_priority && !starting && (!prio_set || has_focus != prio_focus))
				{
					prio_set = true;
					prio_focus = has_focus;
					SetPriorityClass(GetCurrentProcess(), has_focus ? NORMAL_PRIORITY_CLASS : BELOW_NORMAL_PRIORITY_CLASS);
				}
				else if (!focus_priority && prio_set)
				{
					// Reset if setting was disabled
					prio_set = false;
					SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
				}
			}
#endif
			if (restore_rendering_masks)
			{
				gPipeline.popRenderDebugFeatureMask();
				gPipeline.popRenderTypeMask();
			}
			static const LLCachedControl<F32> periodic_rendering("ForcePeriodicRenderingTime", 0.f);
			if (periodic_rendering > F_APPROXIMATELY_ZERO && periodicRenderingTimer.getElapsedTimeF64() > periodic_rendering)
			{
				periodicRenderingTimer.reset();
				restore_rendering_masks = TRUE;
				gPipeline.pushRenderTypeMask();
				gPipeline.pushRenderDebugFeatureMask();
				gPipeline.setAllRenderTypes();
				gPipeline.setAllRenderDebugFeatures();
			}
			else
			{
				restore_rendering_masks = FALSE;
			}
			pingMainloopTimeout("Main:MiscNativeWindowEvents");
			if (gViewerWindow)
			{
				LL_RECORD_BLOCK_TIME(FTM_MESSAGES);
				gViewerWindow->getWindow()->processMiscNativeEvents();
			}
			pingMainloopTimeout("Main:GatherInput");
			if (gViewerWindow)
			{
				LL_RECORD_BLOCK_TIME(FTM_MESSAGES);
				if (!restoreErrorTrap())
				{
					LL_WARNS() << " Someone took over my signal/exception handler (post messagehandling)!" << LL_ENDL;
				}
				gViewerWindow->getWindow()->gatherInput();
			}
#if 1 && !LL_RELEASE_FOR_DOWNLOAD
			if (debugTime.getElapsedTimeF32() > 1.f)
			{
				debugTime.reset();
			}
#endif
			if (auto mem_leak_instance = LLFloaterMemLeak::getInstance())
			{
				mem_leak_instance->idle();
			}
			mainloop.post(newFrame);
			boost::this_fiber::yield();
			if (!LLApp::isExiting())
			{
				pingMainloopTimeout("Main:JoystickKeyboard");
				if (gViewerWindow->getWindow()->getVisible()
					&& gViewerWindow->getActive()
					&& !gViewerWindow->getWindow()->getMinimized()
					&& LLStartUp::getStartupState() == STATE_STARTED
					&& !gViewerWindow->getShowProgress()
					&& !gFocusMgr.focusLocked())
				{
					joystick->scanJoystick();
					gKeyboard->scanKeyboard();
					if (gAgent.isCrouching())
						gAgent.moveUp(-1);
				}
				{
					pauseMainloopTimeout();
					LL_RECORD_BLOCK_TIME(FTM_IDLE);
					idle();
					if (gAres != NULL && gAres->isInitialized())
					{
						pingMainloopTimeout("Main:ServicePump");
						LL_RECORD_BLOCK_TIME(FTM_PUMP);
						{
							LL_RECORD_BLOCK_TIME(FTM_PUMP_ARES);
							gAres->process();
						}
						{
							LL_RECORD_BLOCK_TIME(FTM_PUMP_SERVICE);
							gServicePump->pump();
							{
								LL_RECORD_BLOCK_TIME(FTM_SERVICE_CALLBACK);
								gServicePump->callback();
							}
						}
					}
					resumeMainloopTimeout();
				}
				if (gDoDisconnect && (LLStartUp::getStartupState() == STATE_STARTED))
				{
					pauseMainloopTimeout();
					saveFinalSnapshot();
					disconnectViewer();
					resumeMainloopTimeout();
				}
				if (!LLApp::isExiting())
				{
					pingMainloopTimeout("Main:Display");
					gGLActive = TRUE;
					display();
					pingMainloopTimeout("Main:Snapshot");
					LLFloaterSnapshot::update();
					gGLActive = FALSE;
				}
			}
			pingMainloopTimeout("Main:Sleep");
			pauseMainloopTimeout();
			{
				LL_RECORD_BLOCK_TIME(FTM_SLEEP);
				
				// Record work time (excludes sleep) for load governor
				const S32 work_ms = (S32)(frameTimer.getElapsedTimeF64() * 1000.0);
				AllynLoad::set_work_ms((F32)work_ms);
				
				static const LLCachedControl<bool> run_multiple_threads("RunMultipleThreads",false);
				static const LLCachedControl<S32> yield_time("YieldTime", -1);
				if(yield_time >= 0)
				{
					LL_RECORD_BLOCK_TIME(FTM_YIELD);
					ms_sleep(yield_time);
				}
				// Allyn: background frame pacer. The foreground path is untouched;
				// network, audio, voice and texture fetch keep running, only the
				// main/render cadence is reduced while another window is active.
				const bool viewer_hidden = allynViewerHidden();
				const bool viewer_background = viewer_hidden
					|| (!allynViewerForeground() && !AIFilePicker::activePicker);
				const bool pace_allowed = LLStartUp::getStartupState() >= STATE_STARTED
					&& !gTeleportDisplay;
				if (pace_allowed && viewer_background)
				{
					static LLCachedControl<S32> s_background_frame_ms(gSavedSettings, "BackgroundYieldTime", 40);
					S32 target_ms = llclamp((S32)s_background_frame_ms, 0, 1000);
					if (target_ms > 0 && viewer_hidden)
					{
						// A minimized or hidden viewer has no visible output; let it
						// idle at 10 fps so network/messages still make progress.
						target_ms = llmax(target_ms, 100);
					}
					const S32 sleep_ms = target_ms - work_ms;
					if (target_ms > 0 && sleep_ms > 0)
					{
						// Decode and cache work is batched by the idle loop below;
						// keep it off the CPU during the sleep. Fetch (network) and
						// audio/voice threads are deliberately left running.
						LLAppViewer::getTextureCache()->pause();
						LLAppViewer::getImageDecodeThread()->pause();
						S32 remaining_ms = sleep_ms;
						while (remaining_ms > 0 && !LLApp::isExiting())
						{
							const S32 slice_ms = llmin(remaining_ms, 16);
							ms_sleep((U32)slice_ms);
							remaining_ms -= slice_ms;
							// Wake up as soon as the window is focused or restored,
							// without waiting for the message pump at the next frame.
							if ((viewer_hidden && !allynViewerHidden()) || allynViewerForeground())
							{
								break;
							}
						}
					}
				}
				if (gRandomizeFramerate)
				{
					ms_sleep(rand() % 200);
				}
				if (gPeriodicSlowFrame
					&& (gFrameCount % 10 == 0))
				{
					LL_INFOS() << "Periodic slow frame - sleeping 500 ms" << LL_ENDL;
					ms_sleep(500);
				}
				const F64 max_idle_time = run_multiple_threads ? 0.0 : llmin(.005*10.0*gFrameIntervalSeconds.value(), 0.005);
				idleTimer.reset();
				while(1)
				{
					S32 work_pending = 0;
					S32 io_pending = 0;
					{
						LL_RECORD_BLOCK_TIME(FTM_TEXTURE_CACHE);
						work_pending += LLAppViewer::getTextureCache()->update(1);
					}
					{
						LL_RECORD_BLOCK_TIME(FTM_DECODE);
						work_pending += LLAppViewer::getImageDecodeThread()->update(1);
					}
					{
						LL_RECORD_BLOCK_TIME(FTM_DECODE);
						work_pending += LLAppViewer::getTextureFetch()->update(1);
					}
					{
						LL_RECORD_BLOCK_TIME(FTM_VFS);
						io_pending += LLVFSThread::updateClass(1);
					}
					{
						LL_RECORD_BLOCK_TIME(FTM_LFS);
						io_pending += LLLFSThread::updateClass(1);
					}
					if (io_pending > 1000)
					{
						ms_sleep(llmin(io_pending/100,100));
					}
					F64 idle_time = idleTimer.getElapsedTimeF64();
					if (!work_pending || idle_time >= max_idle_time)
					{
						break;
					}
				}
				if ((LLStartUp::getStartupState() >= STATE_CLEANUP) &&
					(frameTimer.getElapsedTimeF64() > FRAME_STALL_THRESHOLD))
				{
					gFrameStalls++;
				}
				frameTimer.reset();
				if (run_multiple_threads == FALSE)
				{
					LLAppViewer::getTextureCache()->pause();
					LLAppViewer::getImageDecodeThread()->pause();
				}
				resumeMainloopTimeout();
				pingMainloopTimeout("Main:End");
			}
		}
		if (STATE_STARTED == LLStartUp::getStartupState())
			saveFinalSnapshot();
	}
	catch(std::bad_alloc)
	{
		LLMemory::logMemoryInfo(TRUE);
		if (auto mem_leak_instance = LLFloaterMemLeak::getInstance())
			mem_leak_instance->stop();
		LLError::LLCallStacks::print();
		LL_WARNS("AppInit") << "Bad memory allocation in LLAppViewer::mainLoop() - emergency purge and quit" << LL_ENDL;
		gTextureList.allynEmergencyMemoryPurge(true);
		requestQuit();
	}
	delete gServicePump;
	destroyMainloopTimeout();
	LL_INFOS() << "Exiting main_loop" << LL_ENDL;
	return true;
}
void LLAppViewer::flushVFSIO()
{
	LLTimer timer;
	// Do not block shutdown forever on a stuck disk or worker thread.
	const F64 max_wait = 5.0;
	while (true)
	{
		S32 pending = LLVFSThread::updateClass(0);
		pending += LLLFSThread::updateClass(0);
		if (!pending)
		{
			break;
		}
		if (timer.getElapsedTimeF64() >= max_wait)
		{
			LL_WARNS() << "Timed out waiting for pending IO to finish: " << pending << LL_ENDL;
			break;
		}
		LL_INFOS() << "Waiting for pending IO to finish: " << pending << LL_ENDL;
		ms_sleep(100);
	}
}
extern void cleanup_pose_stand(void);
void LLAppViewer::persistInventoryCache()
{
	if (gNoRender || mInventoryCachePersisted)
	{
		return;
	}
	if (gInventory.getRootFolderID().isNull())
	{
		return;
	}
	LL_INFOS("Inventory") << "Persisting inventory cache to disk" << LL_ENDL;
	gInventory.cache(gInventory.getRootFolderID(), gAgent.getID());
	if (gInventory.getLibraryRootFolderID().notNull()
		&& gInventory.getLibraryOwnerID().notNull())
	{
		gInventory.cache(
			gInventory.getLibraryRootFolderID(),
			gInventory.getLibraryOwnerID());
	}
	mInventoryCachePersisted = true;
}
bool LLAppViewer::cleanup()
{
	AllynCrashReport::marcarEtapa("cleanup:inicio");
	persistInventoryCache();
	if (! isError())
	{
		std::string logdir = gDirUtilp->getExpandedFilename(LL_PATH_LOGS, "");
		gDirUtilp->deleteFilesInDir(logdir, "*-*-*-*-*.dmp");
	}
	cleanup_pose_stand();
	LLMortician::setZealous(TRUE);
	LLVoiceClient::getInstance()->terminate();
	disconnectViewer();
	gAgentAvatarp = nullptr;
	LL_INFOS() << "Viewer disconnected" << LL_ENDL;
	AllynCrashReport::marcarEtapa("cleanup:pos-disconnect");
	display_cleanup();
	release_start_screen();
	LLError::logToFixedBuffer(nullptr);
	LL_INFOS() << "Cleaning Up" << LL_ENDL;
	AllynCrashReport::marcarEtapa("cleanup:mesh");
	gMeshRepo.shutdown();
	if(LLHUDManager::instanceExists())
	{
		LLHUDManager::getInstance()->updateEffects();
		LLHUDObject::updateAll();
		LLHUDManager::getInstance()->cleanupEffects();
		LLHUDObject::cleanupHUDObjects();
		LL_INFOS() << "HUD Objects cleaned up" << LL_ENDL;
	}
#if 0
	gTransferManager.cleanup();
#endif
	if(LLHUDManager::instanceExists())
	{
		LLHUDManager::getInstance()->shutdownClass();
	}
	delete gAssetStorage;
	gAssetStorage = nullptr;
	LLPolyMesh::freeAllMeshes();
	LLStartUp::cleanupNameCache();
	if (LLWorldMap::instanceExists())
	{
		LLWorldMap::getInstance()->reset();
	}
	LLCalc::cleanUp();
	AOSystem::deleteSingleton();
	LL_INFOS() << "Global stuff deleted" << LL_ENDL;
	cleanupSavedSettings();
	LL_INFOS() << "Settings patched up" << LL_ENDL;
	void cleanup_menus();
	cleanup_menus();
	flushVFSIO();
	LL_INFOS() << "Shutting down Views" << LL_ENDL;
	AllynCrashReport::marcarEtapa("cleanup:views");
	if( gViewerWindow)
		gViewerWindow->shutdownViews();
	LL_INFOS() << "Cleaning up Inventory" << LL_ENDL;
	gInventory.cleanupInventory();
	LL_INFOS() << "Cleaning up Selections" << LL_ENDL;
	LLSelectMgr::cleanupGlobals();
	LLPostProcess::cleanupClass();
	LL_INFOS() << "Shutting down OpenGL" << LL_ENDL;
	AllynCrashReport::marcarEtapa("cleanup:gl");
	if( gViewerWindow)
	{
		gViewerWindow->shutdownGL();
		delete gViewerWindow;
		gViewerWindow = nullptr;
		LL_INFOS() << "ViewerWindow deleted" << LL_ENDL;
	}
	LL_INFOS() << "Cleaning up Keyboard & Joystick" << LL_ENDL;
	delete gKeyboard;
	gKeyboard = nullptr;
	LL_INFOS() << "Cleaning up Objects" << LL_ENDL;
	LLViewerObject::cleanupVOClasses();
	LLAvatarAppearance::cleanupClass();
	LLTracker::cleanupInstance();
	LLVolumeMgr* volume_manager = LLPrimitive::getVolumeManager();
	if (!volume_manager->cleanup())
	{
		LL_WARNS() << "Remaining references in the volume manager!" << LL_ENDL;
	}
	LLPrimitive::cleanupVolumeManager();
	LL_INFOS() << "Additional Cleanup..." << LL_ENDL;
	LLViewerParcelMgr::cleanupGlobals();
	LLFollowCamMgr::cleanupClass();
	LLPrimitive::cleanupVolumeManager();
	LLWorldMapView::cleanupClass();
	LLFolderViewItem::cleanupClass();
	LLUI::cleanupClass();
	LL_INFOS() << "Cleaning up VFS" << LL_ENDL;
	LLVFile::cleanupClass();
	removeInstanceVfsFiles();
	LL_INFOS() << "Saving Data" << LL_ENDL;
	if (!gSavedSettings.getBOOL("RememberPassword"))
	{
		LLStartUp::deletePasswordFromDisk();
	}
	gSavedPerAccountSettings.setU32("LastLogoff", time_corrected());
	if (!mSecondInstance)
	{
		gSavedSettings.saveToFile(gSavedSettings.getString("ClientSettingsFile"), TRUE);
	}
	if (gSavedSettings.getString("PerAccountSettingsFile").empty())
	{
		LL_INFOS() << "Not saving per-account settings; don't know the account name yet." << LL_ENDL;
	}
	else
	{
		gSavedPerAccountSettings.saveToFile(gSavedSettings.getString("PerAccountSettingsFile"), TRUE);
		LL_INFOS() << "Saved settings" << LL_ENDL;
	}
	LLURLHistory::saveFile("url_history.xml");
	AIFilePicker::saveFile("filepicker_contexts.xml");
	LLFloaterTeleportHistory::saveFile("teleport_history.xml");
	LocalAssetBrowser::deleteSingleton();
	LLMuteList::getInstance()->cache(gAgent.getID());
	if (mPurgeOnExit && !mSecondInstance)
	{
		LL_INFOS() << "Purging all cache files on exit" << LL_ENDL;
		gDirUtilp->deleteFilesInDir(gDirUtilp->getExpandedFilename(LL_PATH_CACHE,""),"*.*");
	}
	writeDebugInfo();
	LLPluginProcessParent::setUseReadThread(false);
	AICurlInterface::shutdownCurl();
	LL_INFOS() << "Shutting down Threads" << LL_ENDL;
	AllynCrashReport::marcarEtapa("cleanup:threads");
	LLTimer idleTimer;
	idleTimer.reset();
	const F64 max_idle_time = 1.f;
	while(true)
	{
		S32 pending = 0;
		pending += LLAppViewer::getTextureCache()->update(1);
		pending += LLAppViewer::getImageDecodeThread()->update(1);
		pending += LLAppViewer::getTextureFetch()->update(1);
		pending += LLVFSThread::updateClass(0);
		pending += LLLFSThread::updateClass(0);
		if (!pending)
		{
			break ;
		}
		else if (idleTimer.getElapsedTimeF64() >= max_idle_time)
		{
			LL_WARNS() << "Quitting with pending background tasks." << LL_ENDL;
			break;
		}
	}
	sTextureFetch->shutdown();
	sTextureCache->shutdown();
	sImageDecodeThread->shutdown();
	sTextureFetch->shutDownTextureCacheThread();
	sTextureFetch->shutDownImageDecodeThread();
	delete sTextureCache;
    sTextureCache = nullptr;
	delete sTextureFetch;
    sTextureFetch = nullptr;
	delete sImageDecodeThread;
    sImageDecodeThread = nullptr;
	LL_INFOS() << "Cleaning up Media and Textures" << LL_ENDL;
	LLViewerMedia::cleanupClass();
	LLViewerParcelMedia::cleanupClass();
	gTextureList.shutdown();
	LLUIImageList::getInstance()->cleanUp();
	LLImage::cleanupClass();
	LLVFSThread::cleanupClass();
	LLLFSThread::cleanupClass();
	LL_INFOS() << "VFS Thread finished" << LL_ENDL;
#ifndef LL_RELEASE_FOR_DOWNLOAD
	LL_INFOS() << "Auditing VFS" << LL_ENDL;
	if(gVFS)
	{
		gVFS->audit();
	}
#endif
	LL_INFOS() << "Misc Cleanup" << LL_ENDL;
	delete gStaticVFS;
	gStaticVFS = nullptr;
	delete gVFS;
	gVFS = nullptr;
	LLWatchdog::getInstance()->cleanup();
	LL_INFOS() << "Shutting down message system" << LL_ENDL;
	end_messaging_system();
	LL_INFOS() << "Message system deleted." << LL_ENDL;
	LLApp::stopErrorThread();
	stopEngineThread();
	AICurlInterface::cleanupCurl();
	gSavedSettings.cleanup();
	gColors.cleanup();
	LLViewerAssetStatsFF::cleanup();
	if (!gLaunchFileOnQuit.empty())
	{
		LL_INFOS() << "Launch file on quit." << LL_ENDL;
#if LL_WINDOWS
		SetCursor(LoadCursor(nullptr, IDC_WAIT));
#endif
		ms_sleep(1000);
		LLWeb::loadURLExternal( gLaunchFileOnQuit );
		LL_INFOS() << "File launched." << LL_ENDL;
	}
	LLWearableType::cleanupClass();
	LLMainLoopRepeater::instance().stop();
	LLPrivateMemoryPoolManager::destroyClass() ;
	ll_close_fail_log();
	LLError::LLCallStacks::cleanup();
	removeMarkerFiles();
	MEM_TRACK_RELEASE
	LL_INFOS() << "Goodbye!" << LL_ENDL;
	AllynCrashReport::marcarEtapa("cleanup:final");
	AllynCrashReport::descartarSessaoLimpa();
	return true;
}
void watchdog_llerrs_callback(const std::string &error_string)
{
	gLLErrorActivated = true;
#ifdef LL_WINDOWS
	RaiseException(0,0,0,nullptr);
#else
	raise(SIGQUIT);
#endif
}
void watchdog_killer_callback()
{
	LLError::setFatalFunction(watchdog_llerrs_callback);
	LL_ERRS() << "Watchdog killer event" << LL_ENDL;
}
bool LLAppViewer::initThreads()
{
#if MEM_TRACK_MEM
	static const bool enable_threads = false;
#else
	static const bool enable_threads = true;
#endif
	bool use_watchdog = gSavedSettings.getBOOL("WatchdogEnabled");
	bool send_reports = gSavedSettings.getS32("CrashSubmitBehavior") == 1;
	if(use_watchdog && send_reports)
	{
		LLWatchdog::getInstance()->init(watchdog_killer_callback);
	}
	if (gSavedSettings.getU32("TexturePipelineVersion") < 1)
	{
		if (gSavedSettings.getF32("HTTPThrottleBandwidth") <= 3000.f)
		{
			gSavedSettings.setF32("HTTPThrottleBandwidth", 15000.f);
		}
		if (gSavedSettings.getU32("CacheSize") < 1024)
		{
			gSavedSettings.setU32("CacheSize", 2048);
		}
		if (gSavedSettings.getS32("TextureFetchUpdateHighPriority") <= 32)
		{
			gSavedSettings.setS32("TextureFetchUpdateHighPriority", 64);
		}
		if (gSavedSettings.getS32("TextureFetchUpdatePriorities") <= 32)
		{
			gSavedSettings.setS32("TextureFetchUpdatePriorities", 64);
		}
		if (gSavedSettings.getS32("TextureFetchUpdateMinMediumPriority") <= 32)
		{
			gSavedSettings.setS32("TextureFetchUpdateMinMediumPriority", 64);
		}
		if (gSavedSettings.getS32("TextureFetchUpdateMaxMediumPriority") <= 256)
		{
			gSavedSettings.setS32("TextureFetchUpdateMaxMediumPriority", 512);
		}
		gSavedSettings.setU32("TexturePipelineVersion", 1);
		LL_INFOS() << "Applied texture pipeline defaults: HTTP throttle "
				   << gSavedSettings.getF32("HTTPThrottleBandwidth")
				   << " kbps, cache " << gSavedSettings.getU32("CacheSize") << " MB" << LL_ENDL;
	}
	startEngineThread();
	AICurlInterface::startCurlThread(&gSavedSettings);
	LLImage::initClass();
	LLVFSThread::initClass(enable_threads && false);
	LLLFSThread::initClass(enable_threads && false);
	S32 decode_threads = 1;
	if (enable_threads)
	{
		S32 cores = (S32)std::thread::hardware_concurrency();
		if (cores <= 0)
		{
			cores = 4;
		}
		decode_threads = llclamp(cores, 2, 12);
		U32 override_threads = gSavedSettings.getU32("ImageDecodeThreads");
		if (override_threads > 0)
		{
			decode_threads = llclamp((S32)override_threads, 1, 16);
		}
		else if (mSecondInstance)
		{
			decode_threads = llmin(decode_threads, 2);
		}
	}
	LL_INFOS() << "Starting image decode with " << decode_threads << " threads" << LL_ENDL;
	LLAppViewer::sImageDecodeThread = new LLImageDecodeThread(enable_threads && true, llmax(decode_threads - 1, 0));
	LLAppViewer::sTextureCache = new LLTextureCache(enable_threads && true);
	LLAppViewer::sTextureFetch = new LLTextureFetch(LLAppViewer::getTextureCache(),
													sImageDecodeThread,
													enable_threads && true,
													app_metrics_qa_mode);
	gMeshRepo.init();
	return true;
}
void errorCallback(const std::string &error_string)
{
	static std::string last_message;
	if(last_message != error_string)
	{
		U32 response = OSMessageBox(error_string, LLTrans::getString("MBFatalError"), OSMB_YESNO);
		if (response == OSBTN_NO)
		{
			last_message = error_string;
			return;
		}
		gLLErrorActivated = true;
		gDebugInfo["FatalMessage"] = error_string;
		LLAppViewer::instance()->writeDebugInfo();
		LLError::crashAndLoop(error_string);
	}
}
void LLAppViewer::initLoggingAndGetLastDuration()
{
	LLError::initForApplication(
				gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "")
								);
	LLError::setFatalFunction(errorCallback);
	initLoggingInternal();
}
void LLAppViewer::initLoggingInternal()
{
	std::string start_marker_file_name = gDirUtilp->getExpandedFilename(LL_PATH_LOGS, START_MARKER_FILE_NAME);
	llstat start_marker_stat;
	llstat exec_marker_stat;
	std::string exec_marker_file_name = gDirUtilp->getExpandedFilename(LL_PATH_LOGS, MARKER_FILE_NAME);
	std::ostringstream duration_log_stream;
	int start_stat_result = LLFile::stat(start_marker_file_name, &start_marker_stat);
	int exec_stat_result = LLFile::stat(exec_marker_file_name, &exec_marker_stat);
	if ( 0 == start_stat_result && 0 == exec_stat_result )
	{
		int elapsed_seconds = exec_marker_stat.st_ctime - start_marker_stat.st_ctime;
		if ( markerIsSameVersion(start_marker_file_name) )
		{
			gLastExecDuration = elapsed_seconds;
		}
		else
		{
			duration_log_stream << "start marker from some other version; duration is not reported";
			gLastExecDuration = -1;
		}
	}
	else
	{
		duration_log_stream << "duration stat failure; start: "<< start_stat_result << " exec: " << exec_stat_result;
		gLastExecDuration = -1;
	}
	std::string duration_log_msg(duration_log_stream.str());
	LLAPRFile start_marker_file ;
	start_marker_file.open(start_marker_file_name, LL_APR_WB);
	if (start_marker_file.getFileHandle())
	{
		recordMarkerVersion(start_marker_file);
		start_marker_file.close();
	}
	if (!duration_log_msg.empty())
	{
		LL_WARNS("MarkerFile") << duration_log_msg << LL_ENDL;
	}
}
bool LLAppViewer::loadSettingsFromDirectory(AIReadAccess<settings_map_type> const& settings_r,
											std::string const& location_key,
											bool set_defaults)
{
	if(!mSettingsLocationList.has(location_key))
	{
		LL_ERRS() << "Requested unknown location: " << location_key << LL_ENDL;
		return false;
	}
	LLSD location = mSettingsLocationList.get(location_key);
	if(!location.has("PathIndex"))
	{
		LL_ERRS() << "Settings location is missing PathIndex value. Settings cannot be loaded." << LL_ENDL;
		return false;
	}
	ELLPath path_index = (ELLPath)(location.get("PathIndex").asInteger());
	if(path_index <= LL_PATH_NONE || path_index >= LL_PATH_LAST)
	{
		LL_ERRS() << "Out of range path index in app_settings/settings_files.xml" << LL_ENDL;
		return false;
	}
	LLSD files = location.get("Files");
	for(LLSD::map_iterator itr = files.beginMap(); itr != files.endMap(); ++itr)
	{
		std::string const settings_group = (*itr).first;
		settings_map_type::const_iterator const settings_group_iter = settings_r->find(settings_group);
		LL_INFOS() << "Attempting to load settings for the group " << settings_group
				<< " - from location " << location_key << LL_ENDL;
		if(settings_group_iter == settings_r->end())
		{
			LL_WARNS() << "No matching settings group for name " << settings_group << LL_ENDL;
			continue;
		}
		LLSD file = (*itr).second;
		std::string full_settings_path;
		if(file.has("NameFromSetting"))
		{
			std::string custom_name_setting = file.get("NameFromSetting");
			LLControlGroup const* control_group = settings_r->find(sGlobalSettingsName)->second;
			if(control_group->controlExists(custom_name_setting))
			{
				full_settings_path = control_group->getString(custom_name_setting);
			}
		}
		if(full_settings_path.empty())
		{
			std::string file_name = file.get("Name");
			full_settings_path = gDirUtilp->getExpandedFilename(path_index, file_name);
		}
		int requirement = 0;
		if(file.has("Requirement"))
		{
			requirement = file.get("Requirement").asInteger();
		}
		if(!settings_group_iter->second->loadFromFile(full_settings_path, set_defaults))
		{
			if(requirement == 1)
			{
				LL_WARNS() << "Error: Cannot load required settings file from: "
						<< full_settings_path << LL_ENDL;
				return false;
			}
			else
			{
				LL_WARNS() << "Cannot load " << full_settings_path << " - No settings found." << LL_ENDL;
			}
		}
		else
		{
			LL_INFOS() << "Loaded settings file " << full_settings_path << LL_ENDL;
		}
	}
	return true;
}
std::string LLAppViewer::getSettingsFilename(const std::string& location_key,
											 const std::string& file)
{
	if(mSettingsLocationList.has(location_key))
	{
		LLSD location = mSettingsLocationList.get(location_key);
		if(location.has("Files"))
		{
			LLSD files = location.get("Files");
			if(files.has(file) && files[file].has("Name"))
			{
				return files.get(file).get("Name").asString();
			}
		}
	}
	return std::string();
}
bool LLAppViewer::initConfiguration()
{
	AIWriteAccess<settings_map_type> settings_w(gSettings);
	settings_map_type& settings(*settings_w);
	settings[sGlobalSettingsName] = &gSavedSettings;
	settings[sPerAccountSettingsName] = &gSavedPerAccountSettings;
	std::string settings_file_list = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "settings_files.xml");
	LLControlGroup settings_control("groups");
	LL_INFOS() << "Loading settings file list" << settings_file_list << LL_ENDL;
	if (0 == settings_control.loadFromFile(settings_file_list))
	{
		OSMessageBox("Cannot load default configuration file " + settings_file_list + " The installation may be corrupted.",
			LLStringUtil::null,OSMB_OK);
		return false;
	}
	mSettingsLocationList = settings_control.getLLSD("Locations");
	bool set_defaults = true;
	if(!loadSettingsFromDirectory(settings_w, "Default", set_defaults))
	{
		OSMessageBox(
			"Unable to load default settings file. The installation may be corrupted.",
			LLStringUtil::null,OSMB_OK);
		return false;
	}
	LLUICtrlFactory::getInstance()->setupPaths();
	LLTrans::parseStrings("strings.xml", default_trans_args);
	gSavedSettings.connectCOAVars(gSavedPerAccountSettings);
	gSavedSettings.setString("ClientSettingsFile",
		gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, getSettingsFilename("Default", "Global")));
	gSavedSettings.setString("VersionChannelName", LLVersionInfo::getChannel());
#if 0
	LLControlVariable* c = gSavedSettings.getControl("ShowConsoleWindow");
	if (c)
	{
		c->setValue(true, false);
	}
	c = gSavedSettings.getControl("AllowMultipleViewers");
	if (c)
	{
		c->setValue(true, false);
	}
#endif
#ifndef	LL_RELEASE_FOR_DOWNLOAD
	gSavedSettings.setBOOL("QAMode", TRUE );
	gSavedSettings.setBOOL("WatchdogEnabled", 0);
#endif
#ifndef LL_WINDOWS
	gSavedSettings.setBOOL("WatchdogEnabled", FALSE);
#endif
	LLFirstUse::addConfigVariable("FirstBalanceIncrease");
	LLFirstUse::addConfigVariable("FirstBalanceDecrease");
	LLFirstUse::addConfigVariable("FirstSit");
	LLFirstUse::addConfigVariable("FirstMap");
	LLFirstUse::addConfigVariable("FirstGoTo");
	LLFirstUse::addConfigVariable("FirstBuild");
	LLFirstUse::addConfigVariable("FirstLeftClickNoHit");
	LLFirstUse::addConfigVariable("FirstTeleport");
	LLFirstUse::addConfigVariable("FirstOverrideKeys");
	LLFirstUse::addConfigVariable("FirstAttach");
	LLFirstUse::addConfigVariable("FirstAO");
	LLFirstUse::addConfigVariable("FirstAppearance");
	LLFirstUse::addConfigVariable("FirstInventory");
	LLFirstUse::addConfigVariable("FirstSandbox");
	LLFirstUse::addConfigVariable("FirstFlexible");
	LLFirstUse::addConfigVariable("FirstDebugMenus");
	LLFirstUse::addConfigVariable("FirstStreamingMusic");
	LLFirstUse::addConfigVariable("FirstStreamingVideo");
	LLFirstUse::addConfigVariable("FirstSculptedPrim");
	LLFirstUse::addConfigVariable("FirstVoice");
	LLFirstUse::addConfigVariable("FirstMedia");
	LLControlGroupCLP clp;
	std::string	cmd_line_config	= gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,
														  "cmd_line.xml");
	clp.configure(cmd_line_config, &gSavedSettings);
	if(!initParseCommandLine(clp))
	{
		LL_WARNS() << "Error parsing command line options.	Command	Line options ignored."  << LL_ENDL;
		LL_INFOS() << "Command	line usage:\n" << clp << LL_ENDL;
		std::ostringstream msg;
		msg << LLTrans::getString("MBCmdLineError") << clp.getErrorMessage();
		OSMessageBox(msg.str(),LLStringUtil::null,OSMB_OK);
		return false;
	}
	if (clp.hasOption("portable"))
	{
		LL_INFOS() << "Attempting to use portable settings and cache!" << LL_ENDL;
		gDirUtilp->makePortable();
		initLoggingInternal();
		LL_INFOS() << "Portable viewer configuration initialized (crash-only logging)!" << LL_ENDL;
	}
	if(clp.hasOption("settings"))
	{
		std::string	user_settings_filename =
			gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS,
										   clp.getOption("settings")[0]);
		gSavedSettings.setString("ClientSettingsFile", user_settings_filename);
		LL_INFOS("Settings")	<< "Using command line specified settings filename: "
			<< user_settings_filename << LL_ENDL;
	}
	else
	{
		std::string channel(LLVersionInfo::getChannel());
		LLStringUtil::toLower(channel);
		switch (LLVersionInfo::getViewerMaturity())
		{
		default:
		case LLVersionInfo::TEST_VIEWER:
		case LLVersionInfo::PROJECT_VIEWER:
		case LLVersionInfo::ALPHA_VIEWER:
		case LLVersionInfo::BETA_VIEWER:
		{
			channel.erase(std::remove_if(channel.begin(), channel.end(), isspace), channel.end());
			break;
		}
		case LLVersionInfo::RELEASE_VIEWER:
			size_t pos = channel.find(' ');
			if (pos != channel.npos)
				channel.erase(pos, channel.npos);
			break;
		}
		std::string settings_filename = gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS,
			llformat("settings_%s.xml", channel.c_str()));
		gSavedSettings.setString("ClientSettingsFile", settings_filename);
		LL_INFOS() << "Using default settings filename from channel: "
			<< settings_filename << LL_ENDL;
	}
	loadSettingsFromDirectory(settings_w, "User");
	clp.notify();
	if(clp.hasOption("disablecrashlogger"))
	{
		LL_WARNS() << "Crashes will be handled by system, stack trace logs and crash logger are both disabled" <<LL_ENDL;
		disableCrashlogger();
	}
	if (gSavedSettings.getBOOL("ShowConsoleWindow"))
	{
		initConsole();
	}
	if(clp.hasOption("help"))
	{
		std::ostringstream msg;
		msg << LLTrans::getString("MBCmdLineUsg") << "\n" << clp;
		LL_INFOS() << msg.str() << LL_ENDL;
		OSMessageBox(
			msg.str(),
			LLStringUtil::null,
			OSMB_OK);
		return false;
	}
	if(clp.hasOption("set"))
	{
		const LLCommandLineParser::token_vector_t& set_values = clp.getOption("set");
		if(0x1 & set_values.size())
		{
			LL_WARNS() << "Invalid '--set' parameter count." << LL_ENDL;
		}
		else
		{
			LLCommandLineParser::token_vector_t::const_iterator itr = set_values.begin();
			for(; itr != set_values.end(); ++itr)
			{
				const std::string& name = *itr;
				const std::string& value = *(++itr);
				LLControlVariable* c = settings[sGlobalSettingsName]->getControl(name);
				if(c)
				{
					c->setValue(value, false);
				}
				else
				{
					LL_WARNS() << "'--set' specified with unknown setting: '"
						<< name << "'." << LL_ENDL;
				}
			}
		}
	}
	if (!gHippoGridManager)
	{
		gHippoGridManager = new HippoGridManager();
		gHippoGridManager->init();
	}
	if (!gHippoLimits)
	{
		gHippoLimits = new HippoLimits();
	}
	if(clp.hasOption("crashonstartup"))
	{
		gCrashOnStartup = TRUE;
	}
	if (clp.hasOption("debugsession"))
	{
		gDebugSession = TRUE;
		gDebugGL = TRUE;
		ll_init_fail_log(gDirUtilp->getExpandedFilename(LL_PATH_LOGS, "test_failures.log"));
	}
	if(clp.hasOption("url"))
	{
		LLStartUp::setStartSLURL(LLSLURL(clp.getOption("url")[0]));
		if(LLStartUp::getStartSLURL().getType() == LLSLURL::LOCATION)
		{
			gHippoGridManager->setCurrentGrid(LLStartUp::getStartSLURL().getGrid());
		}
	}
	else if(clp.hasOption("slurl"))
	{
		LLSLURL start_slurl(clp.getOption("slurl")[0]);
		LLStartUp::setStartSLURL(start_slurl);
	}
	const LLControlVariable* skinfolder = gSavedSettings.getControl("SkinCurrent");
	if(skinfolder && LLStringUtil::null != skinfolder->getValue().asString())
	{
		gDirUtilp->setSkinFolder(skinfolder->getValue().asString(),
								 gSavedSettings.getString("Language"));
	}
	std::string splash_msg;
	LLStringUtil::format_map_t args;
	splash_msg = LLTrans::getString("StartupLoading", args);
	LLSplashScreen::show();
	LLSplashScreen::update(splash_msg);
	LLVolumeMgr* volume_manager = new LLVolumeMgr();
	volume_manager->useMutex();
	LLPrimitive::setVolumeManager(volume_manager);
	gStartTime = totalTime();
	gWindowTitle = LLTrans::getString("APP_NAME") + llformat(" (%d) ", LLVersionInfo::getBuild())
#if LL_DEBUG
		+ "[DEBUG] "
#endif
		+ gArgs;
	LLStringUtil::truncate(gWindowTitle, 255);
	if (LLStartUp::getStartSLURL().isValid() &&
		(gSavedSettings.getBOOL("SLURLPassToOtherInstance")))
	{
		if (sendURLToOtherInstance(LLStartUp::getStartSLURL().getSLURLString()))
		{
			return false;
		}
	}
	if (mSecondInstance && !gSavedSettings.getBOOL("AllowMultipleViewers"))
	{
		OSMessageBox(
			LLTrans::getString("MBAlreadyRunning"),
			LLStringUtil::null,
			OSMB_OK);
		return false;
	}
	if (mSecondInstance)
	{
		LLControlVariable* disable_voice = gSavedSettings.getControl("CmdLineDisableVoice");
		if(disable_voice && !gSavedSettings.getBOOL("VoiceMultiInstance"))
		{
			const BOOL DO_NOT_PERSIST = FALSE;
			disable_voice->setValue(LLSD(TRUE), DO_NOT_PERSIST);
		}
	}
	std::string nextLoginLocation = gSavedSettings.getString( "NextLoginLocation" );
	if ( !nextLoginLocation.empty() )
	{
		LL_DEBUGS("AppInit")<<"set start from NextLoginLocation: "<<nextLoginLocation<<LL_ENDL;
		LLStartUp::setStartSLURL(LLSLURL(nextLoginLocation));
	}
	gLastRunVersion = gSavedSettings.getString("LastRunVersion");
	return true;
}
bool LLAppViewer::initWindow()
{
	LL_INFOS("AppInit") << "Initializing window..." << LL_ENDL;
	gNoRender = gSavedSettings.getBOOL("DisableRendering");
	LLSplashScreen::hide();
	BOOL ignorePixelDepth = gSavedSettings.getBOOL("IgnorePixelDepth");
	gViewerWindow = new LLViewerWindow(gWindowTitle, "Second Life",
		gSavedSettings.getS32("WindowX"), gSavedSettings.getS32("WindowY"),
		gSavedSettings.getS32("WindowWidth"), gSavedSettings.getS32("WindowHeight"),
		FALSE, ignorePixelDepth);
	if (gSavedSettings.getBOOL("FullScreen"))
	{
		gViewerWindow->toggleFullscreen(FALSE);
	}
	if (gSavedSettings.getBOOL("WindowMaximized"))
	{
		gViewerWindow->getWindow()->maximize();
		gViewerWindow->getWindow()->setNativeAspectRatio(gSavedSettings.getF32("FullScreenAspectRatio"));
	}
	if (!gNoRender)
	{
		const bool primary = !isSecondInstance();
		if (primary)
		{
			gSavedSettings.setBOOL("RenderInitError", TRUE);
			gSavedSettings.saveToFile( gSavedSettings.getString("ClientSettingsFile"), TRUE );
		}
		gPipeline.init();
		LL_INFOS("AppInit") << "gPipeline Initialized" << LL_ENDL;
		AllynCrashReport::registrarInicio("init:pipeline-gl");
		stop_glerror();
		gGL.restoreVertexBuffers();
		gViewerWindow->initGLDefaults();
		if (primary)
		{
			gSavedSettings.setBOOL("RenderInitError", FALSE);
			gSavedSettings.saveToFile( gSavedSettings.getString("ClientSettingsFile"), TRUE );
		}
	}
	if(gCrashOnStartup)
	{
		LLAppViewer::instance()->forceErrorLLError();
	}
	LLUI::sWindow = gViewerWindow->getWindow();
	gViewerWindow->setCursor(UI_CURSOR_WAIT);
	gViewerWindow->initBase();
	LL_INFOS("AppInit") << "Window initialization done." << LL_ENDL;
	AllynCrashReport::registrarInicio("init:fim");
	return true;
}
void LLAppViewer::writeDebugInfo(bool isStatic)
{
#if !defined(USE_CRASHPAD)
	std::string* debug_filename;
	debug_filename = ( isStatic
		? getStaticDebugFile()
		: getDynamicDebugFile() );
    LL_INFOS() << "Writing debug file " << *debug_filename << LL_ENDL;
    llofstream out_file(debug_filename->c_str());
	isStatic ?  LLSDSerialize::toPrettyXML(gDebugInfo, out_file)
			 :  LLSDSerialize::toPrettyXML(gDebugInfo["Dynamic"], out_file);
#else
	SET_CRASHPAD_ANNOTATION_VALUE(fatal_message, gDebugInfo["FatalMessage"].asString());
	SET_CRASHPAD_ANNOTATION_VALUE(grid_name, gDebugInfo["GridName"].asString());
	SET_CRASHPAD_ANNOTATION_VALUE(region_name, gDebugInfo["CurrentRegion"].asString());
	SET_CRASHPAD_ANNOTATION_VALUE(cpu_string, gDebugInfo["CPUInfo"]["CPUString"].asString());
	SET_CRASHPAD_ANNOTATION_VALUE(gpu_string, gDebugInfo["GraphicsCard"].asString());
	SET_CRASHPAD_ANNOTATION_VALUE(gl_version, gDebugInfo["GLInfo"]["GLVersion"].asString());
	SET_CRASHPAD_ANNOTATION_VALUE(session_duration, fmt::to_string(LLFrameTimer::getElapsedSeconds()));
	SET_CRASHPAD_ANNOTATION_VALUE(memory_alloc, fmt::to_string((LLMemory::getCurrentRSS() >> 10) / 1000.f));
	SET_CRASHPAD_ANNOTATION_VALUE(memory_sys, fmt::to_string(gDebugInfo["RAMInfo"]["Physical"].asInteger() * 0.001f));
#endif
}
void LLAppViewer::cleanupSavedSettings()
{
	gSavedSettings.setBOOL("MouseSun", FALSE);
	gSavedSettings.setBOOL("UseEnergy", TRUE);
	gSavedSettings.setBOOL("DebugWindowProc", gDebugWindowProc);
	gSavedSettings.setBOOL("ShowObjectUpdates", gShowObjectUpdates);
	if (!gNoRender && gDebugView)
	{
		gSavedSettings.setBOOL("ShowDebugConsole", gDebugView->mDebugConsolep->getVisible());
	}
	BOOL fullscreen = gViewerWindow->getWindow()->getFullscreen();
	BOOL maximized = gViewerWindow->getWindow()->getMaximized();
	if (!fullscreen && !maximized)
	{
		LLCoordScreen window_pos;
		if (gViewerWindow->getWindow()->getPosition(&window_pos))
		{
			gSavedSettings.setS32("WindowX", window_pos.mX);
			gSavedSettings.setS32("WindowY", window_pos.mY);
		}
	}
	gSavedSettings.setF32("MapScale", LLWorldMapView::sMapScale );
	gSavedSettings.setBOOL("ShowHoverTips", LLHoverView::sShowHoverTips);
	if (gAgentCamera.isInitialized() && !mSecondInstance)
	{
		gSavedSettings.setF32("RenderFarClip", gAgentCamera.mDrawDistance);
	}
	LLSpeakerVolumeStorage::deleteSingleton();
}
void LLAppViewer::removeCacheFiles(const std::string& file_mask)
{
	gDirUtilp->deleteFilesInDir(gDirUtilp->getExpandedFilename(LL_PATH_CACHE, ""), file_mask);
}
void LLAppViewer::writeSystemInfo()
{
	if (! gDebugInfo.has("Dynamic") )
		gDebugInfo["Dynamic"] = LLSD::emptyMap();
	gDebugInfo["SLLog"] = LLError::logFileName();
	gDebugInfo["ClientInfo"]["Name"] = LLVersionInfo::getChannel();
	gDebugInfo["ClientInfo"]["MajorVersion"] = LLVersionInfo::getMajor();
	gDebugInfo["ClientInfo"]["MinorVersion"] = LLVersionInfo::getMinor();
	gDebugInfo["ClientInfo"]["PatchVersion"] = LLVersionInfo::getPatch();
	gDebugInfo["ClientInfo"]["BuildVersion"] = LLVersionInfo::getBuild();
	gDebugInfo["ClientInfo"]["AddressSize"] =
#if defined(_WIN64) || defined(__x86_64__)
		"64";
#else
		"32";
#endif
	gDebugInfo["CAFilename"] = gDirUtilp->getCAFile();
	gDebugInfo["CPUInfo"]["CPUString"] = gSysCPU.getCPUString();
	gDebugInfo["CPUInfo"]["CPUFamily"] = gSysCPU.getFamily();
	gDebugInfo["CPUInfo"]["CPUMhz"] = gSysCPU.getMHz();
	gDebugInfo["CPUInfo"]["CPUAltivec"] = gSysCPU.hasAltivec();
	gDebugInfo["CPUInfo"]["CPUSSE"] = gSysCPU.hasSSE();
	gDebugInfo["CPUInfo"]["CPUSSE2"] = gSysCPU.hasSSE2();
	gDebugInfo["RAMInfo"]["Physical"] = LLSD::Integer(gSysMemory.getPhysicalMemoryKB().value());
	gDebugInfo["RAMInfo"]["Allocated"] = LLSD::Integer(gMemoryAllocated.valueInUnits<LLUnits::Kilobytes>());
	gDebugInfo["OSInfo"] = getOSInfo().getOSStringSimple();
	gDebugInfo["GridName"] = LLViewerLogin::getInstance()->getGridLabel();
#ifdef LL_WINDOWS
	DWORD thread_id = GetCurrentThreadId();
	gDebugInfo["MainloopThreadID"] = (S32)thread_id;
#endif
	gDebugInfo["CrashNotHandled"] = (LLSD::Boolean)true;
	std::string crashHostUrl = gSavedSettings.get<std::string>("CrashHostUrl");
	if (!crashHostUrl.empty())
	{
		gDebugInfo["CrashHostUrl"] = crashHostUrl;
	}
	LL_INFOS("SystemInfo") << "Application: " << LLTrans::getString("APP_NAME") << LL_ENDL;
	LL_INFOS("SystemInfo") << "Version: " << LLVersionInfo::getChannelAndVersion() << LL_ENDL;
	time_t now;
	time(&now);
	char tbuffer[256];
	strftime(tbuffer, 256, "%Y-%m-%dT%H:%M:%S %Z", localtime(&now));
	LL_INFOS("SystemInfo") << "Local time: " << tbuffer << LL_ENDL;
	LL_INFOS("SystemInfo") << "CPU info:\n" << gSysCPU << LL_ENDL;
	LL_INFOS("SystemInfo") << "Memory info:\n" << gSysMemory << LL_ENDL;
	LL_INFOS("SystemInfo") << "OS: " << getOSInfo().getOSStringSimple() << LL_ENDL;
	LL_INFOS("SystemInfo") << "OS info: " << getOSInfo() << LL_ENDL;
	LL_INFOS("SystemInfo") << "Timers: " << LLFastTimer::sClockType << LL_ENDL;
	writeDebugInfo();
}
void LLAppViewer::handleViewerCrash()
{
	LL_WARNS("CRASHREPORT") << "Handle viewer crash entry." << LL_ENDL;
	LL_WARNS("CRASHREPORT") << "Last render pool type: " << LLPipeline::sCurRenderPoolType << LL_ENDL ;
	LLMemory::logMemoryInfo(true) ;
	LL_WARNS("CRASHREPORT") << "Allocated memory (KB): " << LLMemory::getAllocatedMemKB() << " available (KB): " << LLMemory::getAvailableMemKB() << LL_ENDL;
	LLError::LLCallStacks::print();
	LLAppViewer* pApp = LLAppViewer::instance();
	if (pApp->beingDebugged())
	{
		abort();
	}
	if (LLApp::isCrashloggerDisabled())
	{
		abort();
	}
	if (pApp->mReportedCrash)
	{
		return;
	}
	pApp->mReportedCrash = TRUE;
	std::string crashHostUrl = gSavedSettings.get<std::string>("CrashHostUrl");
	if (!crashHostUrl.empty())
	{
		gDebugInfo["Dynamic"]["CrashHostUrl"] = crashHostUrl;
	}
	LLParcel* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel();
	if ( parcel && parcel->getMusicURL()[0])
	{
		gDebugInfo["Dynamic"]["ParcelMusicURL"] = parcel->getMusicURL();
	}
	if ( parcel && parcel->getMediaURL()[0])
	{
		gDebugInfo["Dynamic"]["ParcelMediaURL"] = parcel->getMediaURL();
	}
	gDebugInfo["SettingsFilename"] = gSavedSettings.getString("ClientSettingsFile");
	gDebugInfo["CAFilename"] = gDirUtilp->getCAFile();
	gDebugInfo["ViewerExePath"] = gDirUtilp->getExecutablePathAndName();
	gDebugInfo["CurrentPath"] = gDirUtilp->getCurPath();
	gDebugInfo["Dynamic"]["SessionLength"] = F32(LLFrameTimer::getElapsedSeconds());
	gDebugInfo["Dynamic"]["RAMInfo"]["Allocated"] = (LLSD::Integer) LLMemory::getCurrentRSS() >> 10;
	gDebugInfo["StartupState"] = LLStartUp::getStartupStateString();
	gDebugInfo["FirstLogin"] = (LLSD::Boolean) gAgent.isFirstLogin();
	gDebugInfo["FirstRunThisInstall"] = gSavedSettings.getBOOL("FirstRunThisInstall");
	if(gLogoutInProgress)
	{
		gDebugInfo["Dynamic"]["LastExecEvent"] = LAST_EXEC_LOGOUT_CRASH;
	}
	else
	{
		gDebugInfo["Dynamic"]["LastExecEvent"] = gLLErrorActivated ? LAST_EXEC_LLERROR_CRASH : LAST_EXEC_OTHER_CRASH;
	}
	if(gAgent.getRegion())
	{
		gDebugInfo["Dynamic"]["CurrentSimHost"] = gAgent.getRegionHost().getHostName();
		gDebugInfo["Dynamic"]["CurrentRegion"] = gAgent.getRegion()->getName();
		const LLVector3& loc = gAgent.getPositionAgent();
		gDebugInfo["Dynamic"]["CurrentLocationX"] = loc.mV[0];
		gDebugInfo["Dynamic"]["CurrentLocationY"] = loc.mV[1];
		gDebugInfo["Dynamic"]["CurrentLocationZ"] = loc.mV[2];
	}
	if(LLAppViewer::instance()->mMainloopTimeout)
	{
		gDebugInfo["Dynamic"]["MainloopTimeoutState"] = LLAppViewer::instance()->mMainloopTimeout->getState();
	}
	gDebugInfo["Dynamic"]["CrashNotHandled"] = (LLSD::Boolean)false;
	if (gDirUtilp)
	{
		std::string crash_marker_file_name = gDirUtilp->getExpandedFilename(LL_PATH_LOGS,
																			gLLErrorActivated
																			? LLERROR_MARKER_FILE_NAME
																			: ERROR_MARKER_FILE_NAME);
		LLAPRFile crash_marker_file ;
		crash_marker_file.open(crash_marker_file_name, LL_APR_WB);
		if (crash_marker_file.getFileHandle())
		{
			LL_INFOS("MarkerFile") << "Created crash marker file " << crash_marker_file_name << LL_ENDL;
			recordMarkerVersion(crash_marker_file);
		}
		else
		{
			LL_WARNS("MarkerFile") << "Cannot create error marker file " << crash_marker_file_name << LL_ENDL;
		}
	}
	else
	{
		LL_WARNS("MarkerFile") << "No gDirUtilp with which to create error marker file name" << LL_ENDL;
	}
    LL_WARNS("CRASHREPORT") << "no minidump file? ah yeah, boi!" << LL_ENDL;
	gDebugInfo["Dynamic"]["CrashType"]="crash";
	if (gMessageSystem && gDirUtilp)
	{
		std::string filename;
		filename = gDirUtilp->getExpandedFilename(LL_PATH_DUMP, "stats.log");
        LL_DEBUGS("CRASHREPORT") << "recording stats " << filename << LL_ENDL;
		llofstream file(filename.c_str(), std::ios_base::binary);
		if(file.good())
		{
			gMessageSystem->summarizeLogs(file);
			file.close();
		}
        else
        {
            LL_WARNS("CRASHREPORT") << "problem recording stats" << LL_ENDL;
        }
	}
	if (gMessageSystem)
	{
		gMessageSystem->getCircuitInfo(gDebugInfo["CircuitInfo"]);
		gMessageSystem->stopLogging();
	}
	if (LLWorld::instanceExists()) LLWorld::getInstance()->getInfo(gDebugInfo["Dynamic"]);
	pApp->writeDebugInfo(false);
}
void LLAppViewer::recordMarkerVersion(LLAPRFile& marker_file)
{
	std::string marker_version(LLVersionInfo::getChannelAndVersion());
	if ( marker_version.length() > MAX_MARKER_LENGTH )
	{
		LL_WARNS_ONCE("MarkerFile") << "Version length ("<< marker_version.length()<< ")"
									<< " greater than maximum (" << MAX_MARKER_LENGTH << ")"
									<< ": marker matching may be incorrect"
									<< LL_ENDL;
	}
	marker_file.write(marker_version.data(), marker_version.length());
}
bool LLAppViewer::markerIsSameVersion(const std::string& marker_name) const
{
	bool sameVersion = false;
	std::string my_version(LLVersionInfo::getChannelAndVersion());
	char marker_version[MAX_MARKER_LENGTH];
    LLAPRFile marker_file;
	marker_file.open(marker_name, LL_APR_RB);
	if (marker_file.getFileHandle())
	{
		S32 marker_version_length = marker_file.read(marker_version, sizeof(marker_version));
		std::string marker_string(marker_version, marker_version_length);
		if ( 0 == my_version.compare( 0, my_version.length(), marker_version, 0, marker_version_length ) )
		{
			sameVersion = true;
		}
		LL_DEBUGS("MarkerFile") << "Compare markers for '" << marker_name << "': "
								<< "\n   mine '" << my_version    << "'"
								<< "\n marker '" << marker_string << "'"
								<< "\n " << ( sameVersion ? "same" : "different" ) << " version"
								<< LL_ENDL;
		marker_file.close();
	}
	return sameVersion;
}
void LLAppViewer::processMarkerFiles()
{
	bool marker_is_same_version = true;
	mMarkerFileName = gDirUtilp->getExpandedFilename(LL_PATH_LOGS,MARKER_FILE_NAME);
	if (LLAPRFile::isExist(mMarkerFileName, LL_APR_RB))
	{
		marker_is_same_version = markerIsSameVersion(mMarkerFileName);
		LL_DEBUGS("MarkerFile") << "Checking exec marker file for lock..." << LL_ENDL;
		mMarkerFile.open(mMarkerFileName, LL_APR_WB);
		apr_file_t* fMarker = mMarkerFile.getFileHandle() ;
		if (!fMarker)
		{
			LL_INFOS("MarkerFile") << "Exec marker file open failed - assume it is locked." << LL_ENDL;
			mSecondInstance = true;
		}
		else
		{
			if (apr_file_lock(fMarker, APR_FLOCK_NONBLOCK | APR_FLOCK_EXCLUSIVE) != APR_SUCCESS)
			{
				LL_WARNS_ONCE("MarkerFile") << "Locking exec marker failed." << LL_ENDL;
				mSecondInstance = true;
			}
			else
			{
				recordMarkerVersion(mMarkerFile);
				LL_DEBUGS("MarkerFile") << "Exec marker file existed but was not locked; rewritten." << LL_ENDL;
			}
		}
		if (mSecondInstance)
		{
			LL_INFOS("MarkerFile") << "Exec marker '"<< mMarkerFileName << "' owned by another instance" << LL_ENDL;
		}
		else if (marker_is_same_version)
		{
			LL_INFOS("MarkerFile") << "Exec marker '"<< mMarkerFileName << "' found; last exec FROZE" << LL_ENDL;
			gLastExecEvent = LAST_EXEC_FROZE;
		}
		else
		{
			LL_INFOS("MarkerFile") << "Exec marker '"<< mMarkerFileName << "' found, but versions did not match" << LL_ENDL;
		}
	}
	else
	{
		apr_status_t s;
		s = mMarkerFile.open(mMarkerFileName, LL_APR_WB, TRUE);
		if (s == APR_SUCCESS && mMarkerFile.getFileHandle())
		{
			LL_DEBUGS("MarkerFile") << "Exec marker file '"<< mMarkerFileName << "' created." << LL_ENDL;
			if (APR_SUCCESS == apr_file_lock(mMarkerFile.getFileHandle(), APR_FLOCK_NONBLOCK | APR_FLOCK_EXCLUSIVE))
			{
				recordMarkerVersion(mMarkerFile);
				LL_DEBUGS("MarkerFile") << "Exec marker file locked." << LL_ENDL;
			}
			else
			{
				LL_WARNS("MarkerFile") << "Exec marker file cannot be locked." << LL_ENDL;
			}
		}
		else
		{
			LL_WARNS("MarkerFile") << "Failed to create exec marker file '"<< mMarkerFileName << "'." << LL_ENDL;
		}
	}
	std::string logout_marker_file =  gDirUtilp->getExpandedFilename(LL_PATH_LOGS, LOGOUT_MARKER_FILE_NAME);
	if(LLAPRFile::isExist(logout_marker_file, LL_APR_RB))
	{
		if (markerIsSameVersion(logout_marker_file))
		{
			gLastExecEvent = LAST_EXEC_LOGOUT_FROZE;
			LL_INFOS("MarkerFile") << "Logout crash marker '"<< logout_marker_file << "', changing LastExecEvent to LOGOUT_FROZE" << LL_ENDL;
		}
		else
		{
			LL_INFOS("MarkerFile") << "Logout crash marker '"<< logout_marker_file << "' found, but versions did not match" << LL_ENDL;
		}
		LLAPRFile::remove(logout_marker_file);
	}
	std::string llerror_marker_file = gDirUtilp->getExpandedFilename(LL_PATH_LOGS, LLERROR_MARKER_FILE_NAME);
	if(LLAPRFile::isExist(llerror_marker_file, LL_APR_RB))
	{
		if (markerIsSameVersion(llerror_marker_file))
		{
			if ( gLastExecEvent == LAST_EXEC_LOGOUT_FROZE )
			{
				gLastExecEvent = LAST_EXEC_LOGOUT_CRASH;
				LL_INFOS("MarkerFile") << "LLError marker '"<< llerror_marker_file << "' crashed, setting LastExecEvent to LOGOUT_CRASH" << LL_ENDL;
			}
			else
			{
				gLastExecEvent = LAST_EXEC_LLERROR_CRASH;
				LL_INFOS("MarkerFile") << "LLError marker '"<< llerror_marker_file << "' crashed, setting LastExecEvent to LLERROR_CRASH" << LL_ENDL;
			}
		}
		else
		{
			LL_INFOS("MarkerFile") << "LLError marker '"<< llerror_marker_file << "' found, but versions did not match" << LL_ENDL;
		}
		LLAPRFile::remove(llerror_marker_file);
	}
	std::string error_marker_file = gDirUtilp->getExpandedFilename(LL_PATH_LOGS, ERROR_MARKER_FILE_NAME);
	if(LLAPRFile::isExist(error_marker_file, LL_APR_RB))
	{
		if (markerIsSameVersion(error_marker_file))
		{
			if (gLastExecEvent == LAST_EXEC_LOGOUT_FROZE)
			{
				gLastExecEvent = LAST_EXEC_LOGOUT_CRASH;
				LL_INFOS("MarkerFile") << "Error marker '"<< error_marker_file << "' crashed, setting LastExecEvent to LOGOUT_CRASH" << LL_ENDL;
			}
			else
			{
				gLastExecEvent = LAST_EXEC_OTHER_CRASH;
				LL_INFOS("MarkerFile") << "Error marker '"<< error_marker_file << "' crashed, setting LastExecEvent to " << gLastExecEvent << LL_ENDL;
			}
		}
		else
		{
			LL_INFOS("MarkerFile") << "Error marker '"<< error_marker_file << "' marker found, but versions did not match" << LL_ENDL;
		}
		LLAPRFile::remove(error_marker_file);
	}
}
void LLAppViewer::removeMarkerFiles()
{
	if (!mSecondInstance)
	{
		if (mMarkerFile.getFileHandle())
		{
			mMarkerFile.close() ;
			LLAPRFile::remove( mMarkerFileName );
			LL_DEBUGS("MarkerFile") << "removed exec marker '"<<mMarkerFileName<<"'"<< LL_ENDL;
		}
		else
		{
			LL_WARNS("MarkerFile") << "marker '"<<mMarkerFileName<<"' not open"<< LL_ENDL;
 		}
		if (mLogoutMarkerFile.getFileHandle())
		{
			mLogoutMarkerFile.close();
			LLAPRFile::remove( mLogoutMarkerFileName );
			LL_DEBUGS("MarkerFile") << "removed logout marker '"<<mLogoutMarkerFileName<<"'"<< LL_ENDL;
		}
		else
		{
			LLAPRFile::remove(gDirUtilp->getExpandedFilename(LL_PATH_LOGS, LOGOUT_MARKER_FILE_NAME));
		}
	}
	else
	{
		LL_WARNS("MarkerFile") << "leaving markers because this is a second instance" << LL_ENDL;
	}
}
void LLAppViewer::removeDumpDir()
{
#if !defined(USE_CRASHPAD)
	std::string dump_dir = gDirUtilp->getExpandedFilename(LL_PATH_DUMP, "");
	gDirUtilp->deleteDirAndContents(dump_dir);
#endif
}
void LLAppViewer::forceQuit()
{
	LLApp::setQuitting();
}
void LLAppViewer::fastQuit(S32 error_code)
{
	flushVFSIO();
	sendLogoutRequest();
	end_messaging_system();
	S32 final_error_code = error_code ? error_code : (S32)isError();
	removeMarkerFiles();
	AllynCrashReport::descartarSessaoLimpa();
	removeInstanceVfsFiles();
	_exit(final_error_code);
}
void LLAppViewer::requestQuit()
{
	LL_INFOS() << "requestQuit" << LL_ENDL;
	AllynCrashReport::marcarEtapa("quit:pedido");
	LLViewerRegion* region = gAgent.getRegion();
	if( (LLStartUp::getStartupState() < STATE_STARTED) || !region )
	{
		if(region)
		{
			sendLogoutRequest();
		}
		forceQuit();
		return;
	}
	metricsSend(!gDisconnected);
	if (!gDisconnected && isAgentAvatarValid())
	{
		gAgentAvatarp->updateAvatarRezMetrics(true);
	}
	LLHUDEffectSpiral *effectp = (LLHUDEffectSpiral*)LLHUDManager::getInstance()->createViewerEffect(LLHUDObject::LL_HUD_EFFECT_POINT, TRUE);
	effectp->setPositionGlobal(gAgent.getPositionGlobal());
	effectp->setColor(LLColor4U(gAgent.getEffectColor()));
	LLHUDManager::getInstance()->sendEffects();
	effectp->markDead() ;
	if (gFloaterView)
	{
		gFloaterView->closeAllChildren(true);
	}
	send_stats();
	gLogoutTimer.reset();
	mQuitRequested = true;
	if (gViewerWindow && gViewerWindow->getProgressView()
		&& gViewerWindow->getProgressView()->getVisible())
	{
		gLogoutMaxTime = 2.f;
	}
}
static bool finish_quit(const LLSD& notification, const LLSD& response)
{
	S32 option = LLNotificationsUtil::getSelectedOption(notification, response);
	if (option == 0)
	{
		LLAppViewer::instance()->requestQuit();
	}
	return false;
}
static LLNotificationFunctorRegistration finish_quit_reg("ConfirmQuit", finish_quit);
void LLAppViewer::userQuit()
{
	if (gDisconnected || gViewerWindow->getProgressView()->getVisible())
	{
		requestQuit();
	}
	else
	{
		LLNotificationsUtil::add("ConfirmQuit");
	}
}
static bool finish_early_exit(const LLSD& notification, const LLSD& response)
{
	LLAppViewer::instance()->forceQuit();
	return false;
}
void LLAppViewer::earlyExit(const std::string& name, const LLSD& substitutions)
{
	LL_WARNS() << "app_early_exit: " << name << LL_ENDL;
	gDoDisconnect = TRUE;
	LLNotificationsUtil::add(name, substitutions, LLSD(), finish_early_exit);
}
void LLAppViewer::abortQuit()
{
	LL_INFOS() << "abortQuit()" << LL_ENDL;
	mQuitRequested = false;
}
static bool endsWithOld(const std::string& name)
{
	return name.size() >= 4 && name.compare(name.size() - 4, 4, "_old") == 0;
}

static void queueStaleCacheDir(std::vector<std::string>& stale, const std::string& path)
{
	if (!LLFile::isdir(path))
	{
		return;
	}
	if (endsWithOld(path))
	{
		stale.push_back(path);
		return;
	}
	const std::string held = path + "_old";
	if (!LLFile::isdir(held) && LLFile::rename(path, held) == 0)
	{
		stale.push_back(held);
	}
}

static void purgeCefCachesOnStartup()
{
	const std::string cache_root = gDirUtilp->getCacheDir(false);
	const std::string cef_cache = gDirUtilp->add(cache_root, "cef_cache");
	const std::string cef_data = gDirUtilp->add(cache_root, "cef_data");
	std::vector<std::string> stale;

	queueStaleCacheDir(stale, cef_cache + "_old");
	if (LLFile::isdir(cef_cache))
	{
		const std::string held = cef_cache + "_old";
		if (!LLFile::isdir(held) && LLFile::rename(cef_cache, held) == 0)
		{
			stale.push_back(held);
		}
		else
		{
			std::vector<std::string> names;
			std::string name;
			LLDirIterator iter(cef_cache, "*");
			while (iter.next(name))
			{
				names.push_back(name);
			}
			for (const std::string& entry : names)
			{
				queueStaleCacheDir(stale, gDirUtilp->add(cef_cache, entry));
			}
		}
	}
	queueStaleCacheDir(stale, cef_data);

	if (stale.empty())
	{
		return;
	}
	std::thread([stale]() {
		for (const std::string& dir : stale)
		{
			gDirUtilp->deleteDirAndContents(dir);
		}
	}).detach();
}

static bool extendVfsDataFile(const std::string& path, U32 new_size)
{
	if (new_size < 2)
	{
		return false;
	}
	llstat st;
	if (LLFile::stat(path, &st) != 0)
	{
		return true;
	}
	if (st.st_size >= (long)new_size)
	{
		return true;
	}
	LLFILE* fp = LLFile::fopen(path, "r+b");
	if (!fp)
	{
		return false;
	}
	bool grew = false;
	if (fseek(fp, (long)(new_size - 1), SEEK_SET) == 0)
	{
		U8 zero = 0;
		grew = fwrite(&zero, 1, 1, fp) == 1;
	}
	LLFile::close(fp);
	if (grew)
	{
		LL_INFOS("AppCache") << "Grew VFS data file to " << new_size << " bytes" << LL_ENDL;
	}
	else
	{
		LL_WARNS("AppCache") << "Failed to grow VFS data file " << path << LL_ENDL;
	}
	return grew;
}
void LLAppViewer::migrateCacheDirectory()
{
	if (gSavedSettings.getBOOL("MigrateCacheDirectory"))
	{
		gSavedSettings.setBOOL("MigrateCacheDirectory", FALSE);
		std::string old_cache_dir = gDirUtilp->add(gDirUtilp->getOSUserAppDir(), "cache");
		std::string new_cache_dir = gDirUtilp->getCacheDir(true);
		if (gDirUtilp->fileExists(old_cache_dir))
		{
			LL_INFOS() << "Migrating cache from " << old_cache_dir << " to " << new_cache_dir << LL_ENDL;
			S32 file_count = 0;
			std::string file_name;
			std::string mask = "*.*";
			LLDirIterator iter(old_cache_dir, mask);
			while (iter.next(file_name))
			{
				if (file_name == "." || file_name == "..") continue;
				std::string source_path = gDirUtilp->add(old_cache_dir, file_name);
				std::string dest_path = gDirUtilp->add(new_cache_dir, file_name);
				if (!LLFile::rename(source_path, dest_path))
				{
					file_count++;
				}
			}
			LL_INFOS() << "Moved " << file_count << " files" << LL_ENDL;
			gDirUtilp->setCacheDir(old_cache_dir);
			purgeCache();
			gDirUtilp->setCacheDir(new_cache_dir);
			if (LLFile::rmdir(old_cache_dir) != 0)
			{
				LL_WARNS() << "could not delete old cache directory " << old_cache_dir << LL_ENDL;
			}
		}
	}
}
void dumpVFSCaches()
{
	LL_INFOS() << "======= Static VFS ========" << LL_ENDL;
	gStaticVFS->listFiles();
#if LL_WINDOWS
	LL_INFOS() << "======= Dumping static VFS to StaticVFSDump ========" << LL_ENDL;
	WCHAR w_str[MAX_PATH];
	GetCurrentDirectory(MAX_PATH, w_str);
	S32 res = LLFile::mkdir("StaticVFSDump");
	if (res == -1)
	{
		if (errno != EEXIST)
		{
			LL_WARNS() << "Couldn't create dir StaticVFSDump" << LL_ENDL;
		}
	}
	SetCurrentDirectory(utf8str_to_utf16str("StaticVFSDump").c_str());
	gStaticVFS->dumpFiles();
	SetCurrentDirectory(w_str);
#endif
	LL_INFOS() << "========= Dynamic VFS ====" << LL_ENDL;
	gVFS->listFiles();
#if LL_WINDOWS
	LL_INFOS() << "========= Dumping dynamic VFS to VFSDump ====" << LL_ENDL;
	res = LLFile::mkdir("VFSDump");
	if (res == -1)
	{
		if (errno != EEXIST)
		{
			LL_WARNS() << "Couldn't create dir VFSDump" << LL_ENDL;
		}
	}
	SetCurrentDirectory(utf8str_to_utf16str("VFSDump").c_str());
	gVFS->dumpFiles();
	SetCurrentDirectory(w_str);
#endif
}
U32 LLAppViewer::getTextureCacheVersion()
{
	static const U32 TEXTURE_CACHE_VERSION = 9;
	return TEXTURE_CACHE_VERSION ;
}
U32 LLAppViewer::getObjectCacheVersion()
{
	const U32 INDRA_OBJECT_CACHE_VERSION = 14;
	return INDRA_OBJECT_CACHE_VERSION;
}
bool LLAppViewer::initCache()
{
	mPurgeCache = false;
	BOOL read_only = mSecondInstance ? TRUE : FALSE;
	LLAppViewer::getTextureCache()->setReadOnly(read_only) ;
	LLVOCache::getInstance()->setReadOnly(read_only);
	bool texture_cache_mismatch = false;
	if (gSavedSettings.getS32("LocalCacheVersion") != LLAppViewer::getTextureCacheVersion())
	{
		texture_cache_mismatch = true;
		if(!read_only)
		{
			gSavedSettings.setS32("LocalCacheVersion", LLAppViewer::getTextureCacheVersion());
		}
	}
	if (!read_only)
	{
		if (gSavedSettings.getBOOL("PurgeCacheOnStartup") ||
			gSavedSettings.getBOOL("PurgeCacheOnNextStartup"))
		{
            LL_INFOS("AppCache") << "Startup cache purge requested: " << (gSavedSettings.getBOOL("PurgeCacheOnStartup") ? "ALWAYS" : "ONCE") << LL_ENDL;
			gSavedSettings.setBOOL("PurgeCacheOnNextStartup", false);
			mPurgeCache = true;
		}
		migrateCacheDirectory();
		std::string cache_location = gSavedSettings.getString("CacheLocation");
		std::string new_cache_location = gSavedSettings.getString("NewCacheLocation");
		if (new_cache_location != cache_location)
		{
            LL_INFOS("AppCache") << "Cache location changed, cache needs purging" << LL_ENDL;
			gDirUtilp->setCacheDir(gSavedSettings.getString("CacheLocation"));
			purgeCache();
			gSavedSettings.setString("CacheLocation", new_cache_location);
		}
	}
	if (!gDirUtilp->setCacheDir(gSavedSettings.getString("CacheLocation")))
	{
		LL_WARNS("AppCache") << "Unable to set cache location" << LL_ENDL;
		gSavedSettings.setString("CacheLocation", "");
		gSavedSettings.setString("NewCacheLocation", "");
	}
	if (!mSecondInstance)
	{
		purgeCefCachesOnStartup();
		// Remove transient files left behind by the previous session at startup
		// instead of delaying shutdown.
		removeCacheFiles("*.wav");
		removeCacheFiles("*.tmp");
		removeCacheFiles("*.lso");
		removeCacheFiles("*.out");
		removeCacheFiles("*.dsf");
		removeCacheFiles("*.bodypart");
		removeCacheFiles("*.clothing");
		LL_INFOS("AppCache") << "Stale cache files removed" << LL_ENDL;
	}
	if (mPurgeCache && !read_only)
	{
		LLSplashScreen::update(LLTrans::getString("StartupClearingCache"));
		purgeCache();
		texture_cache_mismatch = false;
	}
    {
        std::random_device rnddev;
        std::mt19937 rng(rnddev());
        std::uniform_int_distribution<> dist(0, 4);
        LLSplashScreen::update(LLTrans::getString(
            llformat("StartupInitializingTextureCache%d", dist(rng))));
    }
	const U32 DISK_CACHE_MIN_MB = 64;
	const U32 DISK_CACHE_MAX_MB = 20480;
	U32 cache_mb = gSavedSettings.getU32("CacheSize");
	if (cache_mb > DISK_CACHE_MAX_MB)
	{
		LL_INFOS("AppCache") << "Clamping disk cache from " << cache_mb << " MB to " << DISK_CACHE_MAX_MB << " MB" << LL_ENDL;
		cache_mb = DISK_CACHE_MAX_MB;
		gSavedSettings.setU32("CacheSize", cache_mb);
	}
	const U64Bytes MIN_CACHE_SIZE = U32Megabytes(DISK_CACHE_MIN_MB);
	const U64Bytes MAX_CACHE_SIZE = U32Megabytes(DISK_CACHE_MAX_MB);
	const U64Bytes MAX_VFS_SIZE = U32Megabytes(2047);
	U64Bytes cache_size = U32Megabytes(cache_mb);
	cache_size = llclamp(cache_size, MIN_CACHE_SIZE, MAX_CACHE_SIZE);
	U64Bytes texture_cache_size = ((cache_size * 8) / 10);
	U64Bytes vfs_size = U64Bytes(cache_size) - U64Bytes(texture_cache_size);
	if (vfs_size > MAX_VFS_SIZE)
	{
		vfs_size = MAX_VFS_SIZE;
		texture_cache_size = cache_size - MAX_VFS_SIZE;
	}
	U64Bytes extra(LLAppViewer::getTextureCache()->initCache(LL_PATH_CACHE, texture_cache_size, texture_cache_mismatch));
	texture_cache_size -= extra;
	LLVOCache::getInstance()->initCache(LL_PATH_CACHE, gSavedSettings.getU32("CacheNumberOfRegionsForObjects"), getObjectCacheVersion()) ;
	LLSplashScreen::update(LLTrans::getString("StartupInitializingVFS"));
	vfs_size = llmin(vfs_size + extra, MAX_VFS_SIZE);
	vfs_size = U32Megabytes(vfs_size + U32Bytes(1048575));
	U32Megabytes old_vfs_size(gSavedSettings.getU32("VFSOldSize"));
	bool resize_vfs = !mSecondInstance && (vfs_size != old_vfs_size);
	const bool grow_vfs = resize_vfs && old_vfs_size > U32Megabytes(0) && vfs_size > old_vfs_size;
	if (resize_vfs && !grow_vfs)
	{
		gSavedSettings.setU32("VFSOldSize", U32Megabytes(vfs_size));
	}
	LL_INFOS("AppCache") << "VFS CACHE SIZE: " << U32Megabytes(vfs_size) << LL_ENDL;
	srand(time(nullptr));
	U32 old_salt = gSavedSettings.getU32("VFSSalt");
	U32 new_salt;
	std::string old_vfs_data_file;
	std::string old_vfs_index_file;
	std::string new_vfs_data_file;
	std::string new_vfs_index_file;
	std::string static_vfs_index_file;
	std::string static_vfs_data_file;
	U64Bytes open_vfs_size = vfs_size;
	if (mSecondInstance)
	{
		const std::string pid = llformat("%u", (U32)LLApp::getPid());
		new_vfs_data_file = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, std::string("data.db2.inst.") + pid);
		new_vfs_index_file = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, std::string("index.db2.inst.") + pid);
		LLFile::remove(new_vfs_data_file);
		LLFile::remove(new_vfs_index_file);
		s_instance_vfs_data = new_vfs_data_file;
		s_instance_vfs_index = new_vfs_index_file;
		open_vfs_size = llmin(vfs_size, U64Bytes(U32Megabytes(64)));
	}
	else
	{
		if (gSavedSettings.getBOOL("AllowMultipleViewers"))
		{
			new_salt = old_salt;
		}
		else
		{
			do
			{
				new_salt = rand();
			} while(new_salt == old_salt);
		}
		old_vfs_data_file = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, VFS_DATA_FILE_BASE) + llformat("%u",old_salt);
		llstat s;
		S32 stat_result = LLFile::stat(old_vfs_data_file, &s);
		if (stat_result)
		{
			std::string mask;
			mask = VFS_DATA_FILE_BASE;
			mask += "*";
			std::string dir;
			dir = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "");
			std::string found_file;
			LLDirIterator iter(dir, mask);
			if (iter.next(found_file))
			{
				old_vfs_data_file = gDirUtilp->add(dir, found_file);
				size_t start_pos = found_file.find_last_of('.');
				if (start_pos != std::string::npos && start_pos != 0)
				{
					sscanf(found_file.substr(start_pos+1).c_str(), "%d", &old_salt);
				}
				LL_DEBUGS("AppCache") << "Default vfs data file not present, found: " << old_vfs_data_file << " Old salt: " << old_salt << LL_ENDL;
			}
		}
		old_vfs_index_file = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, VFS_INDEX_FILE_BASE) + llformat("%u",old_salt);
		stat_result = LLFile::stat(old_vfs_index_file, &s);
		if (stat_result)
		{
			LL_WARNS("AppCache") << "Bad or missing vfx index file " << old_vfs_index_file << LL_ENDL;
			LL_WARNS("AppCache") << "Removing old vfs data file " << old_vfs_data_file << LL_ENDL;
			LLFile::remove(old_vfs_data_file);
			LLFile::remove(old_vfs_index_file);
			std::string dir;
			dir = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "");
			std::string mask;
			mask = VFS_DATA_FILE_BASE;
			mask += "*";
			gDirUtilp->deleteFilesInDir(dir, mask);
			mask = VFS_INDEX_FILE_BASE;
			mask += "*";
			gDirUtilp->deleteFilesInDir(dir, mask);
		}
		new_vfs_data_file = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, VFS_DATA_FILE_BASE) + llformat("%u", new_salt);
		new_vfs_index_file = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, VFS_INDEX_FILE_BASE) + llformat("%u", new_salt);
		if (resize_vfs && !grow_vfs)
		{
			LL_DEBUGS("AppCache") << "Removing old vfs and re-sizing" << LL_ENDL;
			LLFile::remove(old_vfs_data_file);
			LLFile::remove(old_vfs_index_file);
		}
		else if (old_salt != new_salt)
		{
			LL_DEBUGS("AppCache") << "Renaming " << old_vfs_data_file << " to " << new_vfs_data_file << LL_ENDL;
			LL_DEBUGS("AppCache") << "Renaming " << old_vfs_index_file << " to " << new_vfs_index_file << LL_ENDL;
			LLFile::rename(old_vfs_data_file, new_vfs_data_file);
			LLFile::rename(old_vfs_index_file, new_vfs_index_file);
		}
		if (grow_vfs && extendVfsDataFile(new_vfs_data_file, U32Bytes(open_vfs_size).value()))
		{
			gSavedSettings.setU32("VFSOldSize", U32Megabytes(vfs_size));
		}
		gSavedSettings.setU32("VFSSalt", new_salt);
	}
	static_vfs_data_file = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "static_data.db2");
	static_vfs_index_file = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "static_index.db2");
	gVFS = LLVFS::createLLVFS(new_vfs_index_file, new_vfs_data_file, false, U32Bytes(open_vfs_size), false);
	if (!gVFS)
	{
		return false;
	}
	gStaticVFS = LLVFS::createLLVFS(static_vfs_index_file, static_vfs_data_file, true, 0, false);
	if (!gStaticVFS)
	{
		return false;
	}
	BOOL success = gVFS->isValid() && gStaticVFS->isValid();
	if (!success)
	{
		return false;
	}
	else
	{
		LLVFile::initClass();
#ifndef LL_RELEASE_FOR_DOWNLOAD
		if (gSavedSettings.getBOOL("DumpVFSCaches"))
		{
			dumpVFSCaches();
		}
#endif
		return true;
	}
}
void LLAppViewer::addOnIdleCallback(const boost::function<void()>& cb)
{
	LLDeferredTaskList::instance().addTask(cb);
}
void LLAppViewer::purgeCache()
{
	LL_INFOS("AppCache") << "Purging Cache and Texture Cache..." << LL_ENDL;
	LLAppViewer::getTextureCache()->purgeCache(LL_PATH_CACHE);
	LLVOCache::getInstance()->removeCache(LL_PATH_CACHE);
	if (!mSecondInstance)
	{
		purgeCefCachesOnStartup();
	}
	std::string mask = "*.*";
	gDirUtilp->deleteFilesInDir(gDirUtilp->getExpandedFilename(LL_PATH_CACHE, ""), mask);
}
std::string LLAppViewer::getSecondLifeTitle() const
{
	return LLTrans::getString("APP_NAME");
}
const std::string& LLAppViewer::getWindowTitle() const
{
	return gWindowTitle;
}
bool finish_disconnect(const LLSD& notification, const LLSD& response)
{
	S32 option = LLNotificationsUtil::getSelectedOption(notification, response);
	if (1 == option)
	{
		LLAppViewer::instance()->forceQuit();
	}
	return false;
}
bool finish_forced_disconnect(const LLSD& notification, const LLSD& response)
{
	LLAppViewer::instance()->forceQuit();
	return false;
}
void LLAppViewer::forceDisconnect(const std::string& mesg)
{
	if (gDoDisconnect)
	{
		return;
	}
	std::string big_reason = LLAgent::sTeleportErrorMessages[mesg];
	if (big_reason.empty())
	{
		big_reason = mesg;
	}
	LLSD args;
	gDoDisconnect = TRUE;
	if (LLStartUp::getStartupState() < STATE_STARTED)
	{
		args["ERROR_MESSAGE"] = big_reason;
		LLNotificationsUtil::add("ErrorMessage", args, LLSD(), &finish_forced_disconnect);
	}
	else
	{
		args["MESSAGE"] = big_reason;
		LLNotificationsUtil::add("YouHaveBeenLoggedOut", args, LLSD(), &finish_disconnect );
	}
}
void LLAppViewer::badNetworkHandler()
{
	gMessageSystem->dumpPacketToLog();
	mPurgeOnExit = TRUE;
	std::ostringstream message;
	message <<
		"The viewer has detected mangled network data indicative\n"
		"of a bad upstream network connection or an incomplete\n"
		"local installation of " << LLAppViewer::instance()->getSecondLifeTitle() << ". \n"
		" \n"
		"Try uninstalling and reinstalling to see if this resolves \n"
		"the issue. \n"
		" \n"
		"If the problem continues, please report the issue at: \n"
		"http://www.AllynViewer.org";
	if (!gHippoGridManager->getCurrentGrid()->getSupportUrl().empty())
	{
		message << "\n\nOr visit the grid support page at: \n"
				<< gHippoGridManager->getCurrentGrid()->getSupportUrl();
	}
	forceDisconnect(message.str());
}
void LLAppViewer::saveFinalSnapshot()
{
	if (!mSavedFinalSnapshot && !gNoRender)
	{
		gSavedSettings.setVector3d("FocusPosOnLogout", gAgentCamera.calcFocusPositionTargetGlobal());
		gSavedSettings.setVector3d("CameraPosOnLogout", gAgentCamera.calcCameraPositionTargetGlobal());
		gViewerWindow->setCursor(UI_CURSOR_WAIT);
		gAgentCamera.changeCameraToThirdPerson( FALSE );
		gSavedSettings.setBOOL("ShowParcelOwners", FALSE);
		idle();
		std::string snap_filename = gDirUtilp->getLindenUserDir(true);
		if (!snap_filename.empty())
		{
			snap_filename += gDirUtilp->getDirDelimiter();
			snap_filename += SCREEN_LAST_FILENAME;
			gViewerWindow->saveSnapshot(snap_filename, gViewerWindow->getWindowWidthRaw(), gViewerWindow->getWindowHeightRaw(), FALSE, TRUE);
			mSavedFinalSnapshot = TRUE;
		}
	}
}
void LLAppViewer::loadNameCache()
{
	std::string filename =
		gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "avatar_name_cache.xml");
	LL_INFOS("AvNameCache") << filename << LL_ENDL;
	llifstream name_cache_stream(filename.c_str());
	if(name_cache_stream.is_open())
	{
		LLAvatarNameCache::importFile(name_cache_stream);
	}
	if (!gCacheName) return;
	std::string name_cache;
	name_cache = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "name.cache");
	llifstream cache_file(name_cache.c_str());
	if(cache_file.is_open())
	{
		if(gCacheName->importFile(cache_file)) return;
	}
}
void LLAppViewer::saveNameCache()
{
	std::string filename =
		gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "avatar_name_cache.xml");
	llofstream name_cache_stream(filename.c_str());
	if(name_cache_stream.is_open())
	{
		LLAvatarNameCache::exportFile(name_cache_stream);
	}
	if (gCacheName)
    {
		std::string name_cache;
		name_cache = gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "name.cache");
        llofstream cache_file(name_cache.c_str());
		if(cache_file.is_open())
		{
			gCacheName->exportFile(cache_file);
		}
	}
}
class LLFrameStatsTimer : public LLFrameTimer
{
public:
	LLFrameStatsTimer(F64 elapsed_already = 0.0)
		: LLFrameTimer()
		{
			mStartTime -= elapsed_already;
		}
};
static LLTrace::BlockTimerStatHandle FTM_AUDIO_UPDATE("Update Audio");
static LLTrace::BlockTimerStatHandle FTM_CLEANUP("Cleanup");
static LLTrace::BlockTimerStatHandle FTM_CLEANUP_DRAWABLES("Drawables");
static LLTrace::BlockTimerStatHandle FTM_CLEANUP_OBJECTS("Objects");
static LLTrace::BlockTimerStatHandle FTM_IDLE_CB("Idle Callbacks");
static LLTrace::BlockTimerStatHandle FTM_LOD_UPDATE("Update LOD");
static LLTrace::BlockTimerStatHandle FTM_OBJECTLIST_UPDATE("Update Objectlist");
static LLTrace::BlockTimerStatHandle FTM_REGION_UPDATE("Update Region");
static LLTrace::BlockTimerStatHandle FTM_WORLD_UPDATE("Update World");
static LLTrace::BlockTimerStatHandle FTM_NETWORK("Network");
static LLTrace::BlockTimerStatHandle FTM_AGENT_NETWORK("Agent Network");
static LLTrace::BlockTimerStatHandle FTM_VLMANAGER("VL Manager");
void LLAppViewer::idle()
{
#define LAZY_FT(str) static LLTrace::BlockTimerStatHandle ftm(str); LL_RECORD_BLOCK_TIME(ftm)
	pingMainloopTimeout("Main:Idle");
	AllynPresence::idle();
	static LLTimer idle_timer;
	{
		LAZY_FT("updateFrameTimeAndCount");
		LLFrameTimer::updateFrameTimeAndCount();
	}
	{
		LAZY_FT("LLEventTimer::updateClass");
		LLEventTimer::updateClass();
	}
	{
		LAZY_FT("LLSmoothInterpolation::updateInterpolants");
		LLSmoothInterpolation::updateInterpolants();
	}
	{
		LAZY_FT("LLMortician::updateClass");
		LLMortician::updateClass();
	}
	F32 dt_raw;
	{
		LAZY_FT("UpdateGlobalTimers");
		dt_raw = idle_timer.getElapsedTimeAndResetF32();
		const F32 MIN_FRAME_RATE = 1.f;
		const F32 MAX_FRAME_RATE = 200.f;
		F32 frame_rate_clamped = 1.f / dt_raw;
		frame_rate_clamped = llclamp(frame_rate_clamped, MIN_FRAME_RATE, MAX_FRAME_RATE);
		gFrameDTClamped = 1.f / frame_rate_clamped;
		gFPSClamped = (frame_rate_clamped + (4.f * gFPSClamped)) / 5.f;
		static LLCachedControl<F32> qas(gSavedSettings, "QuitAfterSeconds");
		if (qas > 0.f)
		{
			if (gRenderStartTime.getElapsedTimeF32() > qas)
			{
				LL_INFOS() << "Quitting after " << qas << " seconds. See setting \"QuitAfterSeconds\"." << LL_ENDL;
				LLAppViewer::instance()->forceQuit();
			}
		}
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_STATEMACHINE);
		gMainThreadEngine.mainloop();
	}
	{
		LAZY_FT("request_initial_instant_messages");
		LLIMProcessing::requestOfflineMessages();
	}
	{
		LAZY_FT("idle_startup");
		if (LLStartUp::getStartupState() < STATE_STARTED)
		{
			gGLActive = TRUE;
			if (!idle_startup())
			{
				gGLActive = FALSE;
				return;
			}
			gGLActive = FALSE;
		}
	}
	F32 yaw = 0.f;
	if (!gDisconnected)
	{
		LL_RECORD_BLOCK_TIME(FTM_NETWORK);
		LLWorld::getInstance()->setSpaceTimeUSec(LLWorld::getInstance()->getSpaceTimeUSec() + (U32)(dt_raw * SEC_TO_MICROSEC));
		static LLCachedControl<bool> rotateRight(gSavedSettings, "RotateRight");
		if (rotateRight)
		{
			gAgent.moveYaw(-1.f);
		}
		{
			LL_RECORD_BLOCK_TIME(FTM_AGENT_AUTOPILOT);
			gAgentPilot.updateTarget();
			gAgent.autoPilot(&yaw);
		}
		static LLFrameTimer agent_update_timer;
		static U32 				last_control_flags;
		F32 agent_update_time = agent_update_timer.getElapsedTimeF32();
		BOOL flags_changed = gAgent.controlFlagsDirty()
							 || (last_control_flags != gAgent.getControlFlags());
		if (flags_changed || (agent_update_time > (1.0f / (F32)AGENT_UPDATES_PER_SECOND)))
		{
			LL_RECORD_BLOCK_TIME(FTM_AGENT_UPDATE);
			last_control_flags = gAgent.getControlFlags();
			send_agent_update(TRUE);
			agent_update_timer.reset();
		}
	}
	{
		LAZY_FT("Frame Stats");
		static LLFrameStatsTimer viewer_stats_timer(SEND_STATS_PERIOD);
		reset_statistics();
		if (viewer_stats_timer.getElapsedTimeF32() >= SEND_STATS_PERIOD && !gDisconnected)
		{
			LL_INFOS() << "Transmitting sessions stats" << LL_ENDL;
			send_stats();
			viewer_stats_timer.reset();
		}
		static LLFrameTimer object_debug_timer;
		if (object_debug_timer.getElapsedTimeF32() > 5.f)
		{
			object_debug_timer.reset();
			if (gObjectList.mNumDeadObjectUpdates)
			{
				LL_INFOS() << "Dead object updates: " << gObjectList.mNumDeadObjectUpdates << LL_ENDL;
				gObjectList.mNumDeadObjectUpdates = 0;
			}
			if (gObjectList.mNumUnknownKills)
			{
				LL_INFOS() << "Kills on unknown objects: " << gObjectList.mNumUnknownKills << LL_ENDL;
				gObjectList.mNumUnknownKills = 0;
			}
			if (gObjectList.mNumUnknownUpdates)
			{
				LL_INFOS() << "Unknown object updates: " << gObjectList.mNumUnknownUpdates << LL_ENDL;
				gObjectList.mNumUnknownUpdates = 0;
			}
			LLViewerAssetStatsFF::record_fps_main(gFPSClamped);
		}
		gFrameStats.addFrameData();
	}
	if (!gDisconnected)
	{
		LL_RECORD_BLOCK_TIME(FTM_NETWORK);
		idleNameCache();
		if (gAgent.getRegion()) LLExperienceCache::instance().idleCoro();
		gFrameStats.start(LLFrameStats::IDLE_NETWORK);
		stop_glerror();
		idleNetwork();
		stop_glerror();
		if (LLStartUp::getStartupState() >= STATE_STARTED)
		{
			LLVOAvatar::updateDrawDistanceSuppression();
			LLVOAvatar::flushDrawDistanceSuppression();
		}
		gFrameStats.start(LLFrameStats::AGENT_MISC);
		idle_afk_check();
		update_statistics();
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_IDLE_CB);
		gEventNotifier.update();
		gIdleCallbacks.callFunctions();
		gInventory.idleNotifyObservers();
		if (auto antispam = NACLAntiSpamRegistry::getIfExists()) antispam->idle();
	}
	{
		static LLTimer report_interval;
		F32 seconds = report_interval.getElapsedTimeF32();
		if (seconds >= app_metrics_interval)
		{
			LAZY_FT("metricsSend");
			metricsSend(!gDisconnected);
			report_interval.reset();
		}
	}
	if (gDisconnected)
	{
		return;
	}
	gViewerWindow->updateUI();
	static const LLCachedControl<bool> hide_tp_screen("AscentDisableTeleportScreens", false);
	if (gTeleportDisplay && !hide_tp_screen)
	{
		if (gAgent.getTeleportState() == LLAgent::TELEPORT_ARRIVING)
		{
			gVLManager.unpackData();
			const F32 max_region_update_time = .001f;
			LLWorld::getInstance()->updateRegions(max_region_update_time);
		}
		return;
	}
	idleAudio();
	LLCoordGL current_mouse = gViewerWindow->getCurrentMouse();
	{
		LAZY_FT("deselectAllIfTooFar");
		LLSelectMgr::getInstance()->deselectAllIfTooFar();
	}
	{
		static LLTrace::BlockTimerStatHandle ftm("Agent Position");
		LL_RECORD_BLOCK_TIME(ftm);
		LLGestureMgr::instance().update();
		gAgent.updateAgentPosition(gFrameDTClamped, yaw, current_mouse.mX, current_mouse.mY);
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_OBJECTLIST_UPDATE);
		gFrameStats.start(LLFrameStats::OBJECT_UPDATE);
		if (!(logoutRequestSent() && hasSavedFinalSnapshot()))
		{
			gObjectList.update(gAgent, *LLWorld::getInstance());
		}
	}
	{
		gFrameStats.start(LLFrameStats::CLEAN_DEAD);
		LL_RECORD_BLOCK_TIME(FTM_CLEANUP);
		{
			LL_RECORD_BLOCK_TIME(FTM_CLEANUP_OBJECTS);
			gObjectList.cleanDeadObjects();
		}
		{
			LL_RECORD_BLOCK_TIME(FTM_CLEANUP_DRAWABLES);
			LLDrawable::cleanupDeadDrawables();
		}
	}
	{
		gFrameStats.start(LLFrameStats::UPDATE_EFFECTS);
		static LLTrace::BlockTimerStatHandle ftm("HUD Effects");
		LL_RECORD_BLOCK_TIME(ftm);
		LLSelectMgr::getInstance()->updateEffects();
		LLHUDManager::getInstance()->cleanupEffects();
		LLHUDManager::getInstance()->sendEffects();
	}
	stop_glerror();
	{
		LL_RECORD_BLOCK_TIME(FTM_NETWORK);
		gVLManager.unpackData();
	}
	{
		LAZY_FT("updateVisibilities");
		LLWorld::getInstance()->updateVisibilities();
	}
	{
		const F32 max_region_update_time = .001f;
		LL_RECORD_BLOCK_TIME(FTM_REGION_UPDATE);
		LLWorld::getInstance()->updateRegions(max_region_update_time);
	}
	if (!gNoRender)
	{
		LAZY_FT("Weather");
#if ENABLE_CLASSIC_CLOUDS
		LLWorld::getInstance()->updateClouds(gFrameDTClamped);
#endif
		gSky.propagateHeavenlyBodies(gFrameDTClamped);
		LLVector3 wind_position_region;
		static LLVector3 average_wind;
		LLViewerRegion *regionp;
		regionp = LLWorld::getInstance()->resolveRegionGlobal(wind_position_region, gAgent.getPositionGlobal());
		if (regionp)
		{
			gWindVec = regionp->mWind.getVelocity(wind_position_region);
			average_wind = regionp->mWind.getAverage();
#if ENABLE_CLASSIC_CLOUDS
			F32 cloud_density = regionp->mCloudLayer.getDensityRegion(wind_position_region);
			gSky.setCloudDensityAtAgent(cloud_density);
#endif
			gSky.setWind(average_wind);
		}
		else
		{
			gWindVec.setVec(0.0f, 0.0f, 0.0f);
		}
	}
	stop_glerror();
	if (!gNoRender)
	{
		LL_RECORD_BLOCK_TIME(FTM_WORLD_UPDATE);
		gFrameStats.start(LLFrameStats::UPDATE_MOVE);
		gPipeline.updateMove();
		gFrameStats.start(LLFrameStats::UPDATE_PARTICLES);
		LLWorld::getInstance()->updateParticles();
	}
	stop_glerror();
	{
		LAZY_FT("Move*");
		if (LLViewerJoystick::getInstance()->getOverrideCamera())
		{
			LLViewerJoystick::getInstance()->moveFlycam();
		}
		else
		{
			if (LLToolMgr::getInstance()->inBuildMode())
			{
				LLViewerJoystick::getInstance()->moveObjects();
			}
			LLMacroAim::instance().update();
			gAgentCamera.updateCamera();
		}
	}
	{
		LAZY_FT("Media Focus");
		LLViewerMediaFocus::getInstance()->update();
	}
	{
		LAZY_FT("MPII::update");
		LLMarketplaceInventoryImporter::update();
	}
	{
		LAZY_FT("MPIN::update");
		LLMarketplaceInventoryNotifications::update();
	}
	{
		LL_RECORD_BLOCK_TIME(FTM_LOD_UPDATE);
		gObjectList.updateApparentAngles(gAgent);
	}
	LLAvatarRenderInfoAccountant::idle();
	{
		LAZY_FT("DeferredTaskRun");
		LLDeferredTaskList::instance().run();
	}
	if (mQuitRequested)
	{
		gGLActive = TRUE;
		idleShutdown();
	}
	stop_glerror();
}
void LLAppViewer::idleShutdown()
{
	AllynCrashReport::marcarEtapa("shutdown:ui");
	const bool skip_ui_wait = gTeleportDisplay
		|| (gViewerWindow && gViewerWindow->getProgressView()
			&& gViewerWindow->getProgressView()->getVisible());
	if (!skip_ui_wait && LLModalDialog::activeCount() > 0)
	{
		return;
	}
	if(gIMMgr)
	{
		gIMMgr->saveIgnoreGroup();
		gIMMgr->disconnectAllSessions();
	}
	if (!skip_ui_wait && gFloaterView
		&& !gFloaterView->allChildrenClosed())
	{
		return;
	}
	static bool saved_snapshot = false;
	if (!saved_snapshot)
	{
		saved_snapshot = true;
		AllynCrashReport::marcarEtapa("shutdown:snapshot");
		saveFinalSnapshot();
		return;
	}
	const F32 SHUTDOWN_UPLOAD_SAVE_TIME = 5.f;
	S32 pending_uploads = gAssetStorage->getNumPendingUploads();
	if (pending_uploads > 0
		&& gLogoutTimer.getElapsedTimeF32() < SHUTDOWN_UPLOAD_SAVE_TIME
		&& !logoutRequestSent())
	{
		static S32 total_uploads = 0;
		total_uploads = llmax(total_uploads, pending_uploads);
		gViewerWindow->setShowProgress(!gSavedSettings.getBOOL("AscentDisableLogoutScreens"));
		S32 finished_uploads = total_uploads - pending_uploads;
		F32 percent = 100.f * finished_uploads / total_uploads;
		gViewerWindow->setProgressPercent(percent);
		gViewerWindow->setProgressString(LLTrans::getString("SavingSettings"));
		return;
	}
	if( !logoutRequestSent() )
	{
		AllynCrashReport::marcarEtapa("shutdown:logout");
		sendLogoutRequest();
		gViewerWindow->setShowProgress(!gSavedSettings.getBOOL("AscentDisableLogoutScreens"));
		gViewerWindow->setProgressPercent(100.f);
		gViewerWindow->setProgressString(LLTrans::getString("LoggingOut"));
		return;
	}
	if( logoutRequestSent()
		&& gLogoutTimer.getElapsedTimeF32() > gLogoutMaxTime )
	{
		AllynCrashReport::marcarEtapa("shutdown:timeout");
		persistInventoryCache();
		forceQuit();
		return;
	}
}
void LLAppViewer::sendLogoutRequest()
{
	AllynPresence::stop();
	if(!mLogoutRequestSent && gMessageSystem)
	{
		LLMessageSystem* msg = gMessageSystem;
		msg->newMessageFast(_PREHASH_LogoutRequest);
		msg->nextBlockFast(_PREHASH_AgentData);
		msg->addUUIDFast(_PREHASH_AgentID, gAgent.getID() );
		msg->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
		gAgent.sendReliableMessage();
		gLogoutTimer.reset();
		gLogoutMaxTime = LOGOUT_REQUEST_TIME;
		mLogoutRequestSent = TRUE;
		if(LLVoiceClient::instanceExists())
		{
			LLVoiceClient::getInstance()->leaveChannel();
		}
		gLogoutInProgress = TRUE;
		if (!mSecondInstance)
		{
			mLogoutMarkerFileName = gDirUtilp->getExpandedFilename(LL_PATH_LOGS,LOGOUT_MARKER_FILE_NAME);
			if (mLogoutMarkerFile.open(mLogoutMarkerFileName, LL_APR_WB) == APR_SUCCESS)
			{
				LL_INFOS() << "Created logout marker file " << mLogoutMarkerFileName << LL_ENDL;
				recordMarkerVersion(mLogoutMarkerFile);
			}
			else
			{
				LL_WARNS() << "Cannot create logout marker file " << mLogoutMarkerFileName << LL_ENDL;
			}
		}
	}
}
void LLAppViewer::idleNameCache()
{
	LLViewerRegion* region = gAgent.getRegion();
	if (!region) return;
	gCacheName->processPending();
	if (!region->capabilitiesReceived()) return;
	bool had_capability = LLAvatarNameCache::hasNameLookupURL();
	std::string name_lookup_url;
	name_lookup_url.reserve(128);
	name_lookup_url = region->getCapability("GetDisplayNames");
	bool have_capability = !name_lookup_url.empty();
	if (have_capability)
	{
		U32 url_size = name_lookup_url.size();
		if (url_size > 0 && name_lookup_url[url_size-1] != '/')
		{
			name_lookup_url += '/';
		}
		LLAvatarNameCache::setNameLookupURL(name_lookup_url);
	}
	else
	{
		LLAvatarNameCache::setNameLookupURL( std::string() );
	}
	if (had_capability != have_capability)
	{
		LLVOAvatar::invalidateNameTags();
	}
	LLAvatarNameCache::idle();
}
#define TIME_THROTTLE_MESSAGES
#ifdef TIME_THROTTLE_MESSAGES
#define CHECK_MESSAGES_DEFAULT_MAX_TIME .020f
static F32 CheckMessagesMaxTime = CHECK_MESSAGES_DEFAULT_MAX_TIME;
#endif
static LLTrace::BlockTimerStatHandle FTM_IDLE_NETWORK("Idle Network");
static LLTrace::BlockTimerStatHandle FTM_MESSAGE_ACKS("Message Acks");
static LLTrace::BlockTimerStatHandle FTM_RETRANSMIT("Retransmit");
static LLTrace::BlockTimerStatHandle FTM_TIMEOUT_CHECK("Timeout Check");
static LLTrace::BlockTimerStatHandle FTM_DYNAMIC_THROTTLE("Dynamic Throttle");
static LLTrace::BlockTimerStatHandle FTM_CHECK_REGION_CIRCUIT("Check Region Circuit");
void LLAppViewer::idleNetwork()
{
	pingMainloopTimeout("idleNetwork");
	LLEventPoll::dispatchPending();
	gObjectList.mNumNewObjects = 0;
	S32 total_decoded = 0;
	static const LLCachedControl<bool> speedTest(gSavedSettings, "SpeedTest");
	if (!speedTest)
	{
		LL_RECORD_BLOCK_TIME(FTM_IDLE_NETWORK);
		LL_PUSH_CALLSTACKS();
		LLTimer check_message_timer;
		const S64 frame_count = gFrameCount;
		F32 total_time = 0.0f;
		while (gMessageSystem->checkAllMessages(frame_count, gServicePump))
		{
			if (gDoDisconnect)
			{
				break;
			}
			total_decoded++;
			gPacketsIn++;
			if (total_decoded > MESSAGE_MAX_PER_FRAME)
			{
				break;
			}
#ifdef TIME_THROTTLE_MESSAGES
			total_time = check_message_timer.getElapsedTimeF32();
			if (total_time >= CheckMessagesMaxTime)
				break;
#endif
		}
		gMessageSystem->processAcks();
#ifdef TIME_THROTTLE_MESSAGES
		if (total_time >= CheckMessagesMaxTime)
		{
			CheckMessagesMaxTime *= 1.035f;
		}
		else
		{
			CheckMessagesMaxTime = CHECK_MESSAGES_DEFAULT_MAX_TIME;
		}
#endif
		gAgent.resetControlFlags();
		S32 remaining_possible_decodes = MESSAGE_MAX_PER_FRAME - total_decoded;
		if( remaining_possible_decodes <= 0 )
		{
			LL_INFOS() << "Maxed out number of messages per frame at " << MESSAGE_MAX_PER_FRAME << LL_ENDL;
		}
		if (gPrintMessagesThisFrame)
		{
			LL_INFOS() << "Decoded " << total_decoded << " msgs this frame!" << LL_ENDL;
			gPrintMessagesThisFrame = FALSE;
		}
	}
	LLViewerStats::getInstance()->mNumNewObjectsStat.addValue(gObjectList.mNumNewObjects);
	gXferManager->retransmitUnackedPackets();
	gAssetStorage->checkForTimeouts();
	gViewerThrottle.updateDynamicThrottle();
	LLViewerRegion *agent_region = gAgent.getRegion();
	if (agent_region && (LLStartUp::getStartupState()==STATE_STARTED))
	{
		LLUUID this_region_id = agent_region->getRegionID();
		bool this_region_alive = agent_region->isAlive();
		if ((mAgentRegionLastAlive && !this_region_alive)
			&& (mAgentRegionLastID == this_region_id))
		{
			forceDisconnect(LLTrans::getString("AgentLostConnection"));
		}
		mAgentRegionLastID = this_region_id;
		mAgentRegionLastAlive = this_region_alive;
	}
}
void LLAppViewer::idleAudio()
{
	gFrameStats.start(LLFrameStats::AUDIO);
	LL_RECORD_BLOCK_TIME(FTM_AUDIO_UPDATE);
	if (gAudiop)
	{
		audio_update_volume();
		audio_update_listener();
		const F32 max_audio_decode_time = 0.002f;
		gAudiop->idle(max_audio_decode_time);
	}
}
void LLAppViewer::shutdownAudio()
{
	if (gAudiop)
	{
		gAudiop->shutdown();
		delete gAudiop;
		gAudiop = NULL;
	}
}
void LLAppViewer::disconnectViewer()
{
	if (gDisconnected)
	{
		return;
	}
	AllynPresence::stop();
	LL_INFOS() << "Disconnecting viewer!" << LL_ENDL;
	AllynCrashReport::marcarEtapa("disconnect:inicio");
	gFrameStats.dump();
	gSavedSettings.setBOOL("FlyingAtExit", gAgent.getFlying() );
	if (!gNoRender)
	{
		if (gFloaterView)
		{
			gFloaterView->restoreAll();
			std::list<LLFloater*> floaters_to_close;
			for (LLView::child_list_const_iter_t it = gFloaterView->getChildList()->begin();
				it != gFloaterView->getChildList()->end();
				++it)
			{
				LLFloater* fl = static_cast<LLFloater*>(*it);
				if (fl
					&& (fl->getName() == "Image Preview"
						|| fl->getName() == "Sound Preview"
						|| fl->getName() == "Animation Preview"
						|| fl->getName() == "perm prefs"
						))
				{
					floaters_to_close.push_back(fl);
				}
			}
			while (!floaters_to_close.empty())
			{
				LLFloater* fl = floaters_to_close.front();
				floaters_to_close.pop_front();
				fl->close();
			}
		}
	}
	if (LLSelectMgr::getInstance())
	{
		LLSelectMgr::getInstance()->deselectAll();
	}
	persistInventoryCache();
	AllynCrashReport::marcarEtapa("disconnect:inventario");
	saveNameCache();
	if (LLExperienceCache::instanceExists())
	{
		LLExperienceCache::instance().cleanup();
	}
	AllynCrashReport::marcarEtapa("disconnect:inventario-ui");
	LLPanelMainInventory::cleanup();
	AllynCrashReport::marcarEtapa("disconnect:agente");
	LLAppearanceMgr::instance().setAttachmentInvLinkEnable(false);
	gAgentWearables.cleanup();
	gAgentCamera.cleanup();
	gAgent.cleanup();
	AllynCrashReport::marcarEtapa("disconnect:mundo");
	if(LLWorld::instanceExists())
	{
		LLWorld::getInstance()->destroyClass();
	}
	LLDestroyClassList::instance().fireCallbacks();
	cleanup_xfer_manager();
	AllynCrashReport::marcarEtapa("disconnect:audio");
	shutdownAudio();
	gDisconnected = TRUE;
}
void LLAppViewer::forceErrorLLError()
{
   	LL_ERRS() << "This is a deliberate llerror" << LL_ENDL;
}
void LLAppViewer::forceErrorBreakpoint()
{
   	LL_WARNS() << "Forcing a deliberate breakpoint" << LL_ENDL;
#ifdef LL_WINDOWS
	DebugBreak();
#else
    asm ("int $3");
#endif
	return;
}
void LLAppViewer::forceErrorBadMemoryAccess()
{
   	LL_WARNS() << "Forcing a deliberate bad memory access" << LL_ENDL;
    S32* crash = nullptr;
	*crash = 0xDEADBEEF;
	return;
}
void LLAppViewer::forceErrorInfiniteLoop()
{
   	LL_WARNS() << "Forcing a deliberate infinite loop" << LL_ENDL;
	while(true)
	{
		;
	}
	return;
}
void LLAppViewer::forceErrorSoftwareException()
{
   	LL_WARNS() << "Forcing a deliberate exception" << LL_ENDL;
	throw;
}
void LLAppViewer::forceErrorDriverCrash()
{
   	LL_WARNS() << "Forcing a deliberate driver crash" << LL_ENDL;
	glDeleteTextures(1, nullptr);
}
void LLAppViewer::initMainloopTimeout(const std::string& state, F32 secs)
{
	if(!mMainloopTimeout)
	{
		mMainloopTimeout = new LLWatchdogTimeout();
		resumeMainloopTimeout(state, secs);
	}
}
void LLAppViewer::destroyMainloopTimeout()
{
	if(mMainloopTimeout)
	{
		delete mMainloopTimeout;
		mMainloopTimeout = nullptr;
	}
}
void LLAppViewer::resumeMainloopTimeout(const std::string& state, F32 secs)
{
	if(mMainloopTimeout)
	{
		if(secs < 0.0f)
		{
			static const LLCachedControl<F32> mainloop_timeout_default("MainloopTimeoutDefault",20);
			secs = mainloop_timeout_default;
		}
		mMainloopTimeout->setTimeout(secs);
		mMainloopTimeout->start(state);
	}
}
void LLAppViewer::pauseMainloopTimeout()
{
	if(mMainloopTimeout)
	{
		mMainloopTimeout->stop();
	}
}
void LLAppViewer::pingMainloopTimeout(const std::string& state, F32 secs)
{
	if(mMainloopTimeout)
	{
		if(secs < 0.0f)
		{
			static const LLCachedControl<F32> mainloop_timeout_default("MainloopTimeoutDefault",20);
			secs = mainloop_timeout_default;
		}
		mMainloopTimeout->setTimeout(secs);
		mMainloopTimeout->ping(state);
	}
}
void LLAppViewer::handleLoginComplete()
{
	initMainloopTimeout("Mainloop Init");
	gDebugInfo["ClientInfo"]["Name"] = LLVersionInfo::getChannel();
	gDebugInfo["ClientInfo"]["MajorVersion"] = LLVersionInfo::getMajor();
	gDebugInfo["ClientInfo"]["MinorVersion"] = LLVersionInfo::getMinor();
	gDebugInfo["ClientInfo"]["PatchVersion"] = LLVersionInfo::getPatch();
	gDebugInfo["ClientInfo"]["BuildVersion"] = LLVersionInfo::getBuild();
	LLParcel* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel();
	if ( parcel && parcel->getMusicURL()[0])
	{
		gDebugInfo["ParcelMusicURL"] = parcel->getMusicURL();
	}
	if ( parcel && parcel->getMediaURL()[0])
	{
		gDebugInfo["ParcelMediaURL"] = parcel->getMediaURL();
	}
	gDebugInfo["SettingsFilename"] = gSavedSettings.getString("ClientSettingsFile");
	gDebugInfo["CAFilename"] = gDirUtilp->getCAFile();
	gDebugInfo["ViewerExePath"] = gDirUtilp->getExecutablePathAndName();
	gDebugInfo["CurrentPath"] = gDirUtilp->getCurPath();
	if(gAgent.getRegion())
	{
		gDebugInfo["CurrentSimHost"] = gAgent.getRegionHost().getHostName();
		gDebugInfo["CurrentRegion"] = gAgent.getRegion()->getName();
	}
	if(LLAppViewer::instance()->mMainloopTimeout)
	{
		gDebugInfo["MainloopTimeoutState"] = LLAppViewer::instance()->mMainloopTimeout->getState();
	}
	mOnLoginCompleted();
	LLNotifications::instance().onLoginCompleted();
	LLUUID id(gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX, true));
	if (id.notNull()) gInventory.consolidateForType(id, LLFolderType::FT_INBOX);
	AllynCrashReport::registrarInicio("login:completo");
	AllynCrashReport::marcarEtapa("mundo");
	writeDebugInfo();
	AllynPresence::start();
}
void LLAppViewer::metricsUpdateRegion(U64 region_handle)
{
	if (0 != region_handle)
	{
		LLViewerAssetStatsFF::set_region_main(region_handle);
		if (LLAppViewer::sTextureFetch)
		{
			LLAppViewer::sTextureFetch->commandSetRegion(region_handle);
		}
		else
		{
			LLViewerAssetStatsFF::set_region_thread1(region_handle);
		}
	}
}
void LLAppViewer::metricsSend(bool enable_reporting)
{
	if (! gViewerAssetStatsMain)
		return;
	if (LLAppViewer::sTextureFetch)
	{
		LLViewerRegion * regionp = gAgent.getRegion();
		if (enable_reporting && regionp)
		{
			std::string	caps_url = regionp->getCapability("ViewerMetrics");
			LLViewerAssetStats * main_stats(new LLViewerAssetStats(*gViewerAssetStatsMain));
			LLAppViewer::sTextureFetch->commandSendMetrics(caps_url,
														   gAgentSessionID,
														   gAgentID,
														   main_stats);
			main_stats = 0;
		}
		else
		{
			LLAppViewer::sTextureFetch->commandDataBreak();
		}
	}
	gViewerAssetStatsMain->reset();
}
