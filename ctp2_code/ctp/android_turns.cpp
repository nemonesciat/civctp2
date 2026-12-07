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

#include <dirent.h>
#include <sys/stat.h>

#include "civapp.h"         // g_civApp, PostLoadSaveGameAction
#include "CivPaths.h"       // g_civPaths: the save folder
#include "gamefile.h"       // GameFile::ReadNote: the turn's message

extern CivApp *   g_civApp;
extern CivPaths * g_civPaths;

namespace
{
	// A turn file that arrived (Java's thread), for the main thread.
	SDL_mutex *     s_lock      = NULL;
	std::string     s_pending;

	// The turn shared last, and the text that went with it.
	std::string     s_lastTurn;
	std::string     s_lastText;

	void Lock()
	{
		if (!s_lock) s_lock = SDL_CreateMutex();
		SDL_LockMutex(s_lock);
	}

	void Unlock()
	{
		SDL_UnlockMutex(s_lock);
	}

	// Java takes modified UTF-8 (an invalid sequence aborts the app). The
	// game's text may hold Latin-1 bytes (a typed message): those become
	// UTF-8; a 4-byte sequence (an emoji), which Java would refuse, a '?'.
	std::string ToUtf8(char const * text)
	{
		std::string const in = text ? text : "";
		std::string out;
		size_t i = 0;
		while (i < in.size())
		{
			unsigned char const c = in[i];
			size_t const n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
			size_t k = 1;
			while (n > 1 && k < n && i + k < in.size()
			       && (static_cast<unsigned char>(in[i + k]) & 0xC0) == 0x80) ++k;
			if (n == 1 || ((n == 2 || n == 3) && k == n))
			{
				out.append(in, i, n);              // valid UTF-8
				i += n;
			}
			else if (n == 4 && k == n)
			{
				out += '?';
				i += n;
			}
			else
			{
				out += static_cast<char>(0xC0 | (c >> 6));     // a Latin-1 byte
				out += static_cast<char>(0x80 | (c & 0x3F));
				++i;
			}
		}
		return out;
	}
}

void android_ShareTurn(char const * path, char const * text)
{
	s_lastTurn = path ? path : "";
	s_lastText = text ? text : "";

	JNIEnv * env      = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
	jobject  activity = static_cast<jobject>(SDL_AndroidGetActivity());
	if (!env || !activity) return;

	jclass    type   = env->GetObjectClass(activity);
	jmethodID share  = env->GetMethodID(type, "shareTurn", "(Ljava/lang/String;Ljava/lang/String;)V");
	if (share)
	{
		jstring jpath = env->NewStringUTF(ToUtf8(path).c_str());
		jstring jtext = env->NewStringUTF(ToUtf8(text).c_str());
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

void android_ShareLastTurn()
{
	std::string path = s_lastTurn;
	std::string text = s_lastText;

	if (path.empty() && g_civPaths)
	{
		// After a restart: the newest email turn in the save folder.
		MBCHAR folder[_MAX_PATH];
		if (g_civPaths->GetSavePath(C3SAVEDIR_GAME, folder))
		{
			time_t newest = 0;
			if (DIR * dir = opendir(folder))
			{
				while (struct dirent * entry = readdir(dir))
				{
					if (strncmp(entry->d_name, "CTP2 Email To", 13) != 0) continue;
					std::string const candidate = std::string(folder) + FILE_SEP + entry->d_name;
					struct stat info;
					if (stat(candidate.c_str(), &info) == 0 && info.st_mtime >= newest)
					{
						newest = info.st_mtime;
						path   = candidate;
					}
				}
				closedir(dir);
			}
		}
		text = "Call to Power II: your turn. Open the file with Call to Power II.";
		MBCHAR note[_MAX_PATH];
		if (!path.empty() && GameFile::ReadNote(path.c_str(), note) && note[0])
		{
			text += "\n\n";
			text += note;
		}
	}

	if (!path.empty())
	{
		android_ShareTurn(path.c_str(), text.c_str());
	}
}

void android_ShowKeyboard(bool shown)
{
	JNIEnv * env      = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
	jobject  activity = static_cast<jobject>(SDL_AndroidGetActivity());
	if (!env || !activity) return;

	jclass    type = env->GetObjectClass(activity);
	jmethodID set  = env->GetStaticMethodID(type, "setKeyboardShown", "(Z)V");
	if (set)
	{
		env->CallStaticVoidMethod(type, set, shown ? JNI_TRUE : JNI_FALSE);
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
