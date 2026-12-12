#ifndef SB_LOGGER_CONFIG_HPP
#define SB_LOGGER_CONFIG_HPP

// Whether there is an operating system to provide threads, files and a console. Bare-metal toolchains also claim to
// be "hosted", so this goes by the target instead.
#if defined(__linux__) || defined(__APPLE__)
#define SB_LOGGER_OS 1
#else
#define SB_LOGGER_OS 0
#endif

#endif  // SB_LOGGER_CONFIG_HPP
