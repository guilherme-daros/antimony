#ifndef SB_LOGGER_CONFIG_HPP
#define SB_LOGGER_CONFIG_HPP

// Whether there is an operating system to provide threads, files and a console. Bare-metal toolchains also claim to
// be "hosted", so this goes by the target instead.
#if defined(__linux__) || defined(__APPLE__)
#define SB_LOGGER_OS 1
#else
#define SB_LOGGER_OS 0
#endif

// Binary logging keeps its text out of the device by placing statics of templates in ELF sections. GCC before 14
// ignores the section attribute there, so the text would be flashed and the decoder would find nothing.
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ < 14
#define SB_LOGGER_HAS_SECTIONS 0
#else
#define SB_LOGGER_HAS_SECTIONS 1
#endif

#endif  // SB_LOGGER_CONFIG_HPP
