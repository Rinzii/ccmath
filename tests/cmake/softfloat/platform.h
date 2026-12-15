#pragma once

#define INLINE static inline

#if defined(_MSC_VER)
	#define THREAD_LOCAL __declspec(thread)
#elif defined(__GNUC__) || defined(__clang__)
	#define THREAD_LOCAL __thread
#elif defined(__cplusplus)
	#define THREAD_LOCAL thread_local
#else
	#define THREAD_LOCAL _Thread_local
#endif
