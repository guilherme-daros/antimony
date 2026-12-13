#ifndef SB_SYSTEM_SIGNALS_HPP
#define SB_SYSTEM_SIGNALS_HPP

#include <csignal>

// The signal names become type names below, so the macros have to go. Each one comes back as a
// constant of the same value, so that code such as std::signal(SIGINT, ...) keeps compiling.
namespace sb::system::detail {
inline constexpr int kSIGHUP = SIGHUP;
inline constexpr int kSIGINT = SIGINT;
inline constexpr int kSIGQUIT = SIGQUIT;
inline constexpr int kSIGILL = SIGILL;
inline constexpr int kSIGTRAP = SIGTRAP;
inline constexpr int kSIGABRT = SIGABRT;
inline constexpr int kSIGBUS = SIGBUS;
inline constexpr int kSIGFPE = SIGFPE;
inline constexpr int kSIGKILL = SIGKILL;
inline constexpr int kSIGUSR1 = SIGUSR1;
inline constexpr int kSIGSEGV = SIGSEGV;
inline constexpr int kSIGUSR2 = SIGUSR2;
inline constexpr int kSIGPIPE = SIGPIPE;
inline constexpr int kSIGALRM = SIGALRM;
inline constexpr int kSIGTERM = SIGTERM;
inline constexpr int kSIGSTKFLT = SIGSTKFLT;
inline constexpr int kSIGCHLD = SIGCHLD;
inline constexpr int kSIGCONT = SIGCONT;
inline constexpr int kSIGSTOP = SIGSTOP;
inline constexpr int kSIGTSTP = SIGTSTP;
inline constexpr int kSIGTTIN = SIGTTIN;
inline constexpr int kSIGTTOU = SIGTTOU;
inline constexpr int kSIGURG = SIGURG;
inline constexpr int kSIGXCPU = SIGXCPU;
inline constexpr int kSIGXFSZ = SIGXFSZ;
inline constexpr int kSIGVTALRM = SIGVTALRM;
inline constexpr int kSIGPROF = SIGPROF;
inline constexpr int kSIGWINCH = SIGWINCH;
inline constexpr int kSIGPOLL = SIGPOLL;
inline constexpr int kSIGPWR = SIGPWR;
inline constexpr int kSIGSYS = SIGSYS;
}  // namespace sb::system::detail

#undef SIGHUP
#undef SIGINT
#undef SIGQUIT
#undef SIGILL
#undef SIGTRAP
#undef SIGABRT
#undef SIGBUS
#undef SIGFPE
#undef SIGKILL
#undef SIGUSR1
#undef SIGSEGV
#undef SIGUSR2
#undef SIGPIPE
#undef SIGALRM
#undef SIGTERM
#undef SIGSTKFLT
#undef SIGCHLD
#undef SIGCONT
#undef SIGSTOP
#undef SIGTSTP
#undef SIGTTIN
#undef SIGTTOU
#undef SIGURG
#undef SIGXCPU
#undef SIGXFSZ
#undef SIGVTALRM
#undef SIGPROF
#undef SIGWINCH
#undef SIGPOLL
#undef SIGPWR
#undef SIGSYS

inline constexpr int SIGHUP = sb::system::detail::kSIGHUP;
inline constexpr int SIGINT = sb::system::detail::kSIGINT;
inline constexpr int SIGQUIT = sb::system::detail::kSIGQUIT;
inline constexpr int SIGILL = sb::system::detail::kSIGILL;
inline constexpr int SIGTRAP = sb::system::detail::kSIGTRAP;
inline constexpr int SIGABRT = sb::system::detail::kSIGABRT;
inline constexpr int SIGBUS = sb::system::detail::kSIGBUS;
inline constexpr int SIGFPE = sb::system::detail::kSIGFPE;
inline constexpr int SIGKILL = sb::system::detail::kSIGKILL;
inline constexpr int SIGUSR1 = sb::system::detail::kSIGUSR1;
inline constexpr int SIGSEGV = sb::system::detail::kSIGSEGV;
inline constexpr int SIGUSR2 = sb::system::detail::kSIGUSR2;
inline constexpr int SIGPIPE = sb::system::detail::kSIGPIPE;
inline constexpr int SIGALRM = sb::system::detail::kSIGALRM;
inline constexpr int SIGTERM = sb::system::detail::kSIGTERM;
inline constexpr int SIGSTKFLT = sb::system::detail::kSIGSTKFLT;
inline constexpr int SIGCHLD = sb::system::detail::kSIGCHLD;
inline constexpr int SIGCONT = sb::system::detail::kSIGCONT;
inline constexpr int SIGSTOP = sb::system::detail::kSIGSTOP;
inline constexpr int SIGTSTP = sb::system::detail::kSIGTSTP;
inline constexpr int SIGTTIN = sb::system::detail::kSIGTTIN;
inline constexpr int SIGTTOU = sb::system::detail::kSIGTTOU;
inline constexpr int SIGURG = sb::system::detail::kSIGURG;
inline constexpr int SIGXCPU = sb::system::detail::kSIGXCPU;
inline constexpr int SIGXFSZ = sb::system::detail::kSIGXFSZ;
inline constexpr int SIGVTALRM = sb::system::detail::kSIGVTALRM;
inline constexpr int SIGPROF = sb::system::detail::kSIGPROF;
inline constexpr int SIGWINCH = sb::system::detail::kSIGWINCH;
inline constexpr int SIGPOLL = sb::system::detail::kSIGPOLL;
inline constexpr int SIGPWR = sb::system::detail::kSIGPWR;
inline constexpr int SIGSYS = sb::system::detail::kSIGSYS;

#include "event/Listener.hpp"
namespace sb::system {
class Signal {
 public:
  enum class Enum {
    SIGHUP = 1,
    SIGINT = 2,
    SIGQUIT = 3,
    SIGILL = 4,
    SIGTRAP = 5,
    SIGABRT = 6,
    SIGBUS = 7,
    SIGFPE = 8,
    SIGKILL = 9,
    SIGUSR1 = 10,
    SIGSEGV = 11,
    SIGUSR2 = 12,
    SIGPIPE = 13,
    SIGALRM = 14,
    SIGTERM = 15,
    SIGSTKFLT = 16,
    SIGCHLD = 17,
    SIGCONT = 18,
    SIGSTOP = 19,
    SIGTSTP = 20,
    SIGTTIN = 21,
    SIGTTOU = 22,
    SIGURG = 23,
    SIGXCPU = 24,
    SIGXFSZ = 25,
    SIGVTALRM = 26,
    SIGPROF = 27,
    SIGWINCH = 28,
    SIGPOLL = 29,
    SIGPWR = 30,
    SIGSYS = 31,
  };

  struct SIGHUP {
    constexpr static auto I = Enum::SIGHUP;
    virtual ~SIGHUP() = default;
    virtual auto onSIGHUP() -> void = 0;
    void operator()() { onSIGHUP(); }
  };

  struct SIGINT {
    constexpr static auto I = Enum::SIGINT;
    virtual ~SIGINT() = default;
    virtual auto onSIGINT() -> void = 0;
    void operator()() { onSIGINT(); }
  };

  struct SIGQUIT {
    constexpr static auto I = Enum::SIGQUIT;
    virtual ~SIGQUIT() = default;
    virtual auto onSIGQUIT() -> void = 0;
    void operator()() { onSIGQUIT(); }
  };

  struct SIGILL {
    constexpr static auto I = Enum::SIGILL;
    virtual ~SIGILL() = default;
    virtual auto onSIGILL() -> void = 0;
    void operator()() { onSIGILL(); }
  };

  struct SIGTRAP {
    constexpr static auto I = Enum::SIGTRAP;
    virtual ~SIGTRAP() = default;
    virtual auto onSIGTRAP() -> void = 0;
    void operator()() { onSIGTRAP(); }
  };

  struct SIGABRT {
    constexpr static auto I = Enum::SIGABRT;
    virtual ~SIGABRT() = default;
    virtual auto onSIGABRT() -> void = 0;
    void operator()() { onSIGABRT(); }
  };

  struct SIGBUS {
    constexpr static auto I = Enum::SIGBUS;
    virtual ~SIGBUS() = default;
    virtual auto onSIGBUS() -> void = 0;
    void operator()() { onSIGBUS(); }
  };

  struct SIGFPE {
    constexpr static auto I = Enum::SIGFPE;
    virtual ~SIGFPE() = default;
    virtual auto onSIGFPE() -> void = 0;
    void operator()() { onSIGFPE(); }
  };

  struct SIGKILL {
    constexpr static auto I = Enum::SIGKILL;
    virtual ~SIGKILL() = default;
    virtual auto onSIGKILL() -> void = 0;
    void operator()() { onSIGKILL(); }
  };

  struct SIGUSR1 {
    constexpr static auto I = Enum::SIGUSR1;
    virtual ~SIGUSR1() = default;
    virtual auto onSIGUSR1() -> void = 0;
    void operator()() { onSIGUSR1(); }
  };

  struct SIGSEGV {
    constexpr static auto I = Enum::SIGSEGV;
    virtual ~SIGSEGV() = default;
    virtual auto onSIGSEGV() -> void = 0;
    void operator()() { onSIGSEGV(); }
  };

  struct SIGUSR2 {
    constexpr static auto I = Enum::SIGUSR2;
    virtual ~SIGUSR2() = default;
    virtual auto onSIGUSR2() -> void = 0;
    void operator()() { onSIGUSR2(); }
  };

  struct SIGPIPE {
    constexpr static auto I = Enum::SIGPIPE;
    virtual ~SIGPIPE() = default;
    virtual auto onSIGPIPE() -> void = 0;
    void operator()() { onSIGPIPE(); }
  };

  struct SIGALRM {
    constexpr static auto I = Enum::SIGALRM;
    virtual ~SIGALRM() = default;
    virtual auto onSIGALRM() -> void = 0;
    void operator()() { onSIGALRM(); }
  };

  struct SIGTERM {
    constexpr static auto I = Enum::SIGTERM;
    virtual ~SIGTERM() = default;
    virtual auto onSIGTERM() -> void = 0;
    void operator()() { onSIGTERM(); }
  };

  struct SIGSTKFLT {
    constexpr static auto I = Enum::SIGSTKFLT;
    virtual ~SIGSTKFLT() = default;
    virtual auto onSIGSTKFLT() -> void = 0;
    void operator()() { onSIGSTKFLT(); }
  };

  struct SIGCHLD {
    constexpr static auto I = Enum::SIGCHLD;
    virtual ~SIGCHLD() = default;
    virtual auto onSIGCHLD() -> void = 0;
    void operator()() { onSIGCHLD(); }
  };

  struct SIGCONT {
    constexpr static auto I = Enum::SIGCONT;
    virtual ~SIGCONT() = default;
    virtual auto onSIGCONT() -> void = 0;
    void operator()() { onSIGCONT(); }
  };

  struct SIGSTOP {
    constexpr static auto I = Enum::SIGSTOP;
    virtual ~SIGSTOP() = default;
    virtual auto onSIGSTOP() -> void = 0;
    void operator()() { onSIGSTOP(); }
  };

  struct SIGTSTP {
    constexpr static auto I = Enum::SIGTSTP;
    virtual ~SIGTSTP() = default;
    virtual auto onSIGTSTP() -> void = 0;
    void operator()() { onSIGTSTP(); }
  };

  struct SIGTTIN {
    constexpr static auto I = Enum::SIGTTIN;
    virtual ~SIGTTIN() = default;
    virtual auto onSIGTTIN() -> void = 0;
    void operator()() { onSIGTTIN(); }
  };

  struct SIGTTOU {
    constexpr static auto I = Enum::SIGTTOU;
    virtual ~SIGTTOU() = default;
    virtual auto onSIGTTOU() -> void = 0;
    void operator()() { onSIGTTOU(); }
  };

  struct SIGURG {
    constexpr static auto I = Enum::SIGURG;
    virtual ~SIGURG() = default;
    virtual auto onSIGURG() -> void = 0;
    void operator()() { onSIGURG(); }
  };

  struct SIGXCPU {
    constexpr static auto I = Enum::SIGXCPU;
    virtual ~SIGXCPU() = default;
    virtual auto onSIGXCPU() -> void = 0;
    void operator()() { onSIGXCPU(); }
  };

  struct SIGXFSZ {
    constexpr static auto I = Enum::SIGXFSZ;
    virtual ~SIGXFSZ() = default;
    virtual auto onSIGXFSZ() -> void = 0;
    void operator()() { onSIGXFSZ(); }
  };

  struct SIGVTALRM {
    constexpr static auto I = Enum::SIGVTALRM;
    virtual ~SIGVTALRM() = default;
    virtual auto onSIGVTALRM() -> void = 0;
    void operator()() { onSIGVTALRM(); }
  };

  struct SIGPROF {
    constexpr static auto I = Enum::SIGPROF;
    virtual ~SIGPROF() = default;
    virtual auto onSIGPROF() -> void = 0;
    void operator()() { onSIGPROF(); }
  };

  struct SIGWINCH {
    constexpr static auto I = Enum::SIGWINCH;
    virtual ~SIGWINCH() = default;
    virtual auto onSIGWINCH() -> void = 0;
    void operator()() { onSIGWINCH(); }
  };

  struct SIGPOLL {
    constexpr static auto I = Enum::SIGPOLL;
    virtual ~SIGPOLL() = default;
    virtual auto onSIGPOLL() -> void = 0;
    void operator()() { onSIGPOLL(); }
  };

  struct SIGPWR {
    constexpr static auto I = Enum::SIGPWR;
    virtual ~SIGPWR() = default;
    virtual auto onSIGPWR() -> void = 0;
    void operator()() { onSIGPWR(); }
  };

  struct SIGSYS {
    constexpr static auto I = Enum::SIGSYS;
    virtual ~SIGSYS() = default;
    virtual auto onSIGSYS() -> void = 0;
    void operator()() { onSIGSYS(); }
  };
};

inline auto Notify(Signal::Enum s) -> void {
  switch (s) {
    case Signal::Enum::SIGHUP:
      sb::event::Listener<Signal::SIGHUP>::Notify();
      break;
    case Signal::Enum::SIGINT:
      sb::event::Listener<Signal::SIGINT>::Notify();
      break;
    case Signal::Enum::SIGQUIT:
      sb::event::Listener<Signal::SIGQUIT>::Notify();
      break;
    case Signal::Enum::SIGILL:
      sb::event::Listener<Signal::SIGILL>::Notify();
      break;
    case Signal::Enum::SIGTRAP:
      sb::event::Listener<Signal::SIGTRAP>::Notify();
      break;
    case Signal::Enum::SIGABRT:
      sb::event::Listener<Signal::SIGABRT>::Notify();
      break;
    case Signal::Enum::SIGBUS:
      sb::event::Listener<Signal::SIGBUS>::Notify();
      break;
    case Signal::Enum::SIGFPE:
      sb::event::Listener<Signal::SIGFPE>::Notify();
      break;
    case Signal::Enum::SIGKILL:
      sb::event::Listener<Signal::SIGKILL>::Notify();
      break;
    case Signal::Enum::SIGUSR1:
      sb::event::Listener<Signal::SIGUSR1>::Notify();
      break;
    case Signal::Enum::SIGSEGV:
      sb::event::Listener<Signal::SIGSEGV>::Notify();
      break;
    case Signal::Enum::SIGUSR2:
      sb::event::Listener<Signal::SIGUSR2>::Notify();
      break;
    case Signal::Enum::SIGPIPE:
      sb::event::Listener<Signal::SIGPIPE>::Notify();
      break;
    case Signal::Enum::SIGALRM:
      sb::event::Listener<Signal::SIGALRM>::Notify();
      break;
    case Signal::Enum::SIGTERM:
      sb::event::Listener<Signal::SIGTERM>::Notify();
      break;
    case Signal::Enum::SIGSTKFLT:
      sb::event::Listener<Signal::SIGSTKFLT>::Notify();
      break;
    case Signal::Enum::SIGCHLD:
      sb::event::Listener<Signal::SIGCHLD>::Notify();
      break;
    case Signal::Enum::SIGCONT:
      sb::event::Listener<Signal::SIGCONT>::Notify();
      break;
    case Signal::Enum::SIGSTOP:
      sb::event::Listener<Signal::SIGSTOP>::Notify();
      break;
    case Signal::Enum::SIGTSTP:
      sb::event::Listener<Signal::SIGTSTP>::Notify();
      break;
    case Signal::Enum::SIGTTIN:
      sb::event::Listener<Signal::SIGTTIN>::Notify();
      break;
    case Signal::Enum::SIGTTOU:
      sb::event::Listener<Signal::SIGTTOU>::Notify();
      break;
    case Signal::Enum::SIGURG:
      sb::event::Listener<Signal::SIGURG>::Notify();
      break;
    case Signal::Enum::SIGXCPU:
      sb::event::Listener<Signal::SIGXCPU>::Notify();
      break;
    case Signal::Enum::SIGXFSZ:
      sb::event::Listener<Signal::SIGXFSZ>::Notify();
      break;
    case Signal::Enum::SIGVTALRM:
      sb::event::Listener<Signal::SIGVTALRM>::Notify();
      break;
    case Signal::Enum::SIGPROF:
      sb::event::Listener<Signal::SIGPROF>::Notify();
      break;
    case Signal::Enum::SIGWINCH:
      sb::event::Listener<Signal::SIGWINCH>::Notify();
      break;
    case Signal::Enum::SIGPOLL:
      sb::event::Listener<Signal::SIGPOLL>::Notify();
      break;
    case Signal::Enum::SIGPWR:
      sb::event::Listener<Signal::SIGPWR>::Notify();
      break;
    case Signal::Enum::SIGSYS:
      sb::event::Listener<Signal::SIGSYS>::Notify();
      break;
  }
}
}  // namespace sb::system

#endif  // SB_SYSTEM_SIGNALS_HPP
