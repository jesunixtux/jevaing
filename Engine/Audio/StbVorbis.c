/* Ogg Vorbis decoder used by Engine/Audio/Audio.cpp. stb_vorbis is public
   domain / MIT (see THIRD_PARTY.md) and is fetched with the other stb headers. */
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4244 4245 4456 4457 4701 4996)
#endif

#include "stb_vorbis.c"

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
