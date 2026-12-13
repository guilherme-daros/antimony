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

#include "event/Notifier.hpp"
namespace sb::system {
// Signal listeners run on a bus of their own, so that other events do not hold them up.
using SignalBus = sb::event::Bus<sb::event::Name<"signals">>;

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
    SIGUSR1 = 10,
    SIGSEGV = 11,
    SIGUSR2 = 12,
    SIGPIPE = 13,
    SIGALRM = 14,
    SIGTERM = 15,
    SIGSTKFLT = 16,
    SIGCHLD = 17,
    SIGCONT = 18,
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
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGHUP;
    virtual ~SIGHUP() = default;
    virtual auto onSIGHUP() -> void = 0;
    void operator()() { onSIGHUP(); }
  };

  struct SIGINT {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGINT;
    virtual ~SIGINT() = default;
    virtual auto onSIGINT() -> void = 0;
    void operator()() { onSIGINT(); }
  };

  struct SIGQUIT {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGQUIT;
    virtual ~SIGQUIT() = default;
    virtual auto onSIGQUIT() -> void = 0;
    void operator()() { onSIGQUIT(); }
  };

  struct SIGILL {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGILL;
    virtual ~SIGILL() = default;
    virtual auto onSIGILL() -> void = 0;
    void operator()() { onSIGILL(); }
  };

  struct SIGTRAP {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGTRAP;
    virtual ~SIGTRAP() = default;
    virtual auto onSIGTRAP() -> void = 0;
    void operator()() { onSIGTRAP(); }
  };

  struct SIGABRT {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGABRT;
    virtual ~SIGABRT() = default;
    virtual auto onSIGABRT() -> void = 0;
    void operator()() { onSIGABRT(); }
  };

  struct SIGBUS {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGBUS;
    virtual ~SIGBUS() = default;
    virtual auto onSIGBUS() -> void = 0;
    void operator()() { onSIGBUS(); }
  };

  struct SIGFPE {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGFPE;
    virtual ~SIGFPE() = default;
    virtual auto onSIGFPE() -> void = 0;
    void operator()() { onSIGFPE(); }
  };

  struct SIGUSR1 {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGUSR1;
    virtual ~SIGUSR1() = default;
    virtual auto onSIGUSR1() -> void = 0;
    void operator()() { onSIGUSR1(); }
  };

  struct SIGSEGV {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGSEGV;
    virtual ~SIGSEGV() = default;
    virtual auto onSIGSEGV() -> void = 0;
    void operator()() { onSIGSEGV(); }
  };

  struct SIGUSR2 {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGUSR2;
    virtual ~SIGUSR2() = default;
    virtual auto onSIGUSR2() -> void = 0;
    void operator()() { onSIGUSR2(); }
  };

  struct SIGPIPE {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGPIPE;
    virtual ~SIGPIPE() = default;
    virtual auto onSIGPIPE() -> void = 0;
    void operator()() { onSIGPIPE(); }
  };

  struct SIGALRM {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGALRM;
    virtual ~SIGALRM() = default;
    virtual auto onSIGALRM() -> void = 0;
    void operator()() { onSIGALRM(); }
  };

  struct SIGTERM {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGTERM;
    virtual ~SIGTERM() = default;
    virtual auto onSIGTERM() -> void = 0;
    void operator()() { onSIGTERM(); }
  };

  struct SIGSTKFLT {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGSTKFLT;
    virtual ~SIGSTKFLT() = default;
    virtual auto onSIGSTKFLT() -> void = 0;
    void operator()() { onSIGSTKFLT(); }
  };

  struct SIGCHLD {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGCHLD;
    virtual ~SIGCHLD() = default;
    virtual auto onSIGCHLD() -> void = 0;
    void operator()() { onSIGCHLD(); }
  };

  struct SIGCONT {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGCONT;
    virtual ~SIGCONT() = default;
    virtual auto onSIGCONT() -> void = 0;
    void operator()() { onSIGCONT(); }
  };

  struct SIGTSTP {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGTSTP;
    virtual ~SIGTSTP() = default;
    virtual auto onSIGTSTP() -> void = 0;
    void operator()() { onSIGTSTP(); }
  };

  struct SIGTTIN {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGTTIN;
    virtual ~SIGTTIN() = default;
    virtual auto onSIGTTIN() -> void = 0;
    void operator()() { onSIGTTIN(); }
  };

  struct SIGTTOU {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGTTOU;
    virtual ~SIGTTOU() = default;
    virtual auto onSIGTTOU() -> void = 0;
    void operator()() { onSIGTTOU(); }
  };

  struct SIGURG {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGURG;
    virtual ~SIGURG() = default;
    virtual auto onSIGURG() -> void = 0;
    void operator()() { onSIGURG(); }
  };

  struct SIGXCPU {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGXCPU;
    virtual ~SIGXCPU() = default;
    virtual auto onSIGXCPU() -> void = 0;
    void operator()() { onSIGXCPU(); }
  };

  struct SIGXFSZ {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGXFSZ;
    virtual ~SIGXFSZ() = default;
    virtual auto onSIGXFSZ() -> void = 0;
    void operator()() { onSIGXFSZ(); }
  };

  struct SIGVTALRM {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGVTALRM;
    virtual ~SIGVTALRM() = default;
    virtual auto onSIGVTALRM() -> void = 0;
    void operator()() { onSIGVTALRM(); }
  };

  struct SIGPROF {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGPROF;
    virtual ~SIGPROF() = default;
    virtual auto onSIGPROF() -> void = 0;
    void operator()() { onSIGPROF(); }
  };

  struct SIGWINCH {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGWINCH;
    virtual ~SIGWINCH() = default;
    virtual auto onSIGWINCH() -> void = 0;
    void operator()() { onSIGWINCH(); }
  };

  struct SIGPOLL {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGPOLL;
    virtual ~SIGPOLL() = default;
    virtual auto onSIGPOLL() -> void = 0;
    void operator()() { onSIGPOLL(); }
  };

  struct SIGPWR {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGPWR;
    virtual ~SIGPWR() = default;
    virtual auto onSIGPWR() -> void = 0;
    void operator()() { onSIGPWR(); }
  };

  struct SIGSYS {
    using Bus = SignalBus;
    constexpr static auto I = Enum::SIGSYS;
    virtual ~SIGSYS() = default;
    virtual auto onSIGSYS() -> void = 0;
    void operator()() { onSIGSYS(); }
  };
};

inline auto Notify(Signal::Enum s) -> void {
  switch (s) {
    case Signal::Enum::SIGHUP:
      sb::event::Notify<Signal::SIGHUP>();
      break;
    case Signal::Enum::SIGINT:
      sb::event::Notify<Signal::SIGINT>();
      break;
    case Signal::Enum::SIGQUIT:
      sb::event::Notify<Signal::SIGQUIT>();
      break;
    case Signal::Enum::SIGILL:
      sb::event::Notify<Signal::SIGILL>();
      break;
    case Signal::Enum::SIGTRAP:
      sb::event::Notify<Signal::SIGTRAP>();
      break;
    case Signal::Enum::SIGABRT:
      sb::event::Notify<Signal::SIGABRT>();
      break;
    case Signal::Enum::SIGBUS:
      sb::event::Notify<Signal::SIGBUS>();
      break;
    case Signal::Enum::SIGFPE:
      sb::event::Notify<Signal::SIGFPE>();
      break;
    case Signal::Enum::SIGUSR1:
      sb::event::Notify<Signal::SIGUSR1>();
      break;
    case Signal::Enum::SIGSEGV:
      sb::event::Notify<Signal::SIGSEGV>();
      break;
    case Signal::Enum::SIGUSR2:
      sb::event::Notify<Signal::SIGUSR2>();
      break;
    case Signal::Enum::SIGPIPE:
      sb::event::Notify<Signal::SIGPIPE>();
      break;
    case Signal::Enum::SIGALRM:
      sb::event::Notify<Signal::SIGALRM>();
      break;
    case Signal::Enum::SIGTERM:
      sb::event::Notify<Signal::SIGTERM>();
      break;
    case Signal::Enum::SIGSTKFLT:
      sb::event::Notify<Signal::SIGSTKFLT>();
      break;
    case Signal::Enum::SIGCHLD:
      sb::event::Notify<Signal::SIGCHLD>();
      break;
    case Signal::Enum::SIGCONT:
      sb::event::Notify<Signal::SIGCONT>();
      break;
    case Signal::Enum::SIGTSTP:
      sb::event::Notify<Signal::SIGTSTP>();
      break;
    case Signal::Enum::SIGTTIN:
      sb::event::Notify<Signal::SIGTTIN>();
      break;
    case Signal::Enum::SIGTTOU:
      sb::event::Notify<Signal::SIGTTOU>();
      break;
    case Signal::Enum::SIGURG:
      sb::event::Notify<Signal::SIGURG>();
      break;
    case Signal::Enum::SIGXCPU:
      sb::event::Notify<Signal::SIGXCPU>();
      break;
    case Signal::Enum::SIGXFSZ:
      sb::event::Notify<Signal::SIGXFSZ>();
      break;
    case Signal::Enum::SIGVTALRM:
      sb::event::Notify<Signal::SIGVTALRM>();
      break;
    case Signal::Enum::SIGPROF:
      sb::event::Notify<Signal::SIGPROF>();
      break;
    case Signal::Enum::SIGWINCH:
      sb::event::Notify<Signal::SIGWINCH>();
      break;
    case Signal::Enum::SIGPOLL:
      sb::event::Notify<Signal::SIGPOLL>();
      break;
    case Signal::Enum::SIGPWR:
      sb::event::Notify<Signal::SIGPWR>();
      break;
    case Signal::Enum::SIGSYS:
      sb::event::Notify<Signal::SIGSYS>();
      break;
  }
}
}  // namespace sb::system

#endif  // SB_SYSTEM_SIGNALS_HPP
