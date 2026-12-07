//----------------------------------------------------------------------------
//
// Play by text (Android build), see android_turns.h.
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "android_turns.h"

#if defined(__ANDROID__)

#include <jni.h>
#include <string>
#include <SDL2/SDL.h>
#include <SDL2/SDL_system.h>

#include "civapp.h"         // g_civApp, PostLoadSaveGameAction

extern CivApp * g_civApp;

namespace
{
	// A turn file that arrived (Java's thread), for the main thread.
	SDL_mutex *     s_lock      = NULL;
	std::string     s_pending;

	void Lock()
	{
		if (!s_lock) s_lock = SDL_CreateMutex();
		SDL_LockMutex(s_lock);
	}

	void Unlock()
	{
		SDL_UnlockMutex(s_lock);
	}
}

void android_ShareTurn(char const * path, char const * text)
{
	JNIEnv * env      = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
	jobject  activity = static_cast<jobject>(SDL_AndroidGetActivity());
	if (!env || !activity) return;

	jclass    type   = env->GetObjectClass(activity);
	jmethodID share  = env->GetMethodID(type, "shareTurn", "(Ljava/lang/String;Ljava/lang/String;)V");
	if (share)
	{
		jstring jpath = env->NewStringUTF(path);
		jstring jtext = env->NewStringUTF(text ? text : "");
		env->CallVoidMethod(activity, share, jpath, jtext);
		env->DeleteLocalRef(jpath);
		env->DeleteLocalRef(jtext);
	}
	if (env->ExceptionCheck())
	{
		env->ExceptionClear();
	}
	env->DeleteLocalRef(type);
	env->DeleteLocalRef(activity);
}

void android_TurnsFrame()
{
	std::string path;
	Lock();
	path.swap(s_pending);
	Unlock();

	if (!path.empty() && g_civApp)
	{
		// As the Load Game screen does: the game loads it at its next step.
		g_civApp->PostLoadSaveGameAction(path.c_str());
	}
}

// CTP2Activity.nativeTurnReceived: a turn file was copied to path.
extern "C" JNIEXPORT void JNICALL
Java_org_ctp2_overhaul_CTP2Activity_nativeTurnReceived(JNIEnv * env, jclass, jstring jpath)
{
	char const * path = env->GetStringUTFChars(jpath, NULL);
	if (path)
	{
		Lock();
		s_pending = path;
		Unlock();
		env->ReleaseStringUTFChars(jpath, path);
	}
}

#endif
