/*
 * kd-mummer4 (BeagleMUM) 0.1.0rc1 CLI launcher and RAM-budget controller.
 * Derivative packaging of MUMmer 4.0.1 under the Artistic License 2.0.
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits.h>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#endif

#ifndef KD_MUMMER4_VERSION
#define KD_MUMMER4_VERSION "0.1.0rc1"
#endif

#ifndef PACKAGE_VERSION
#define PACKAGE_VERSION "4.0.1"
#endif

namespace {

bool file_is_executable(const std::string& path) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return false;
  return S_ISREG(st.st_mode) && (access(path.c_str(), X_OK) == 0);
}

std::string basename_of(const std::string& path) {
  auto pos = path.find_last_of('/');
  return (pos == std::string::npos) ? path : path.substr(pos + 1);
}

std::string dirname_of(const std::string& path) {
  auto pos = path.find_last_of('/');
  if (pos == std::string::npos) return ".";
  if (pos == 0) return "/";
  return path.substr(0, pos);
}

std::string resolve_exe_dir(const char* argv0) {
  char raw_path[PATH_MAX];
  std::string exe_path;
#ifdef __APPLE__
  uint32_t sz = sizeof(raw_path);
  if (_NSGetExecutablePath(raw_path, &sz) == 0) {
    exe_path = raw_path;
  }
#elif defined(__linux__)
  ssize_t n = readlink("/proc/self/exe", raw_path, sizeof(raw_path) - 1);
  if (n > 0) {
    raw_path[n] = '\0';
    exe_path = raw_path;
  }
#endif
  if (exe_path.empty() && argv0) {
    exe_path = argv0;
  }
  char resolved[PATH_MAX];
  if (!exe_path.empty() && realpath(exe_path.c_str(), resolved) != nullptr) {
    return dirname_of(resolved);
  }
  return dirname_of(exe_path);
}

std::string find_libexec_dir(const std::string& exe_dir) {
  std::vector<std::string> candidates = {
      exe_dir + "/libexec",
      exe_dir + "/../libexec/kd-mummer4",
      exe_dir + "/build/libexec",
  };
  for (const auto& c : candidates) {
    if (file_is_executable(c + "/nucmer")) {
      return c;
    }
  }
  return exe_dir + "/libexec";
}

uint64_t detect_ram_bytes() {
  uint64_t ram_bytes = 0;
#ifdef __APPLE__
  size_t sz = sizeof(ram_bytes);
  if (sysctlbyname("hw.memsize", &ram_bytes, &sz, nullptr, 0) != 0) ram_bytes = 0;
#elif defined(__linux__)
  long pages = sysconf(_SC_PHYS_PAGES);
  long pgsz = sysconf(_SC_PAGE_SIZE);
  if (pages > 0 && pgsz > 0) ram_bytes = static_cast<uint64_t>(pages) * static_cast<uint64_t>(pgsz);
#endif
  return ram_bytes;
}

unsigned int detect_cpu_cores() {
  unsigned int n = std::thread::hardware_concurrency();
  return n > 0 ? n : 1;
}

bool parse_mem_budget(const char* str, uint64_t* out_bytes) {
  if (!str || !*str) return false;
  char* p = nullptr;
  double val = std::strtod(str, &p);
  if (p == str || !(val > 0.0) || !std::isfinite(val)) return false;
  while (*p && std::isspace(static_cast<unsigned char>(*p))) ++p;
  double mult = 1.0;
  if (*p != '\0') {
    char u = static_cast<char>(std::toupper(static_cast<unsigned char>(*p)));
    if (u == 'B' && p[1] == '\0') {
      mult = 1.0;
      ++p;
    } else {
      if (u == 'K') mult = 1024.0;
      else if (u == 'M') mult = 1024.0 * 1024.0;
      else if (u == 'G') mult = 1024.0 * 1024.0 * 1024.0;
      else if (u == 'T') mult = 1024.0 * 1024.0 * 1024.0 * 1024.0;
      else return false;
      ++p;
      if (*p == 'i' || *p == 'I') ++p;
      if (*p == 'b' || *p == 'B') ++p;
    }
    if (*p != '\0') return false;
  }
  double total = val * mult;
  if (!std::isfinite(total) || total < 1.0 || total > 1.8e19) return false;
  *out_bytes = static_cast<uint64_t>(total + 0.5);
  return true;
}

bool is_valid_subcommand(const std::string& cmd) {
  static const char* const kTools[] = {
      "nucmer", "promer", "mummer", "delta-filter", "show-coords",
      "show-snps", "show-diff", "show-aligns", "show-tiling", "dnadiff",
      "mummerplot", "delta2vcf", "repeat-match", "annotate", "combineMUMs",
      "exact-tandems", "mgaps", "prenuc", "postnuc", "prepro", "postpro",
  };
  for (const char* t : kTools) {
    if (cmd == t) return true;
  }
  return false;
}

int print_doctor(const std::string& libexec_dir) {
  static const char* const kCore[] = {
      "nucmer", "promer", "mummer", "delta-filter", "show-coords",
      "show-snps", "show-diff", "show-aligns", "show-tiling", "dnadiff",
  };
  bool all_ok = true;
  std::vector<std::string> missing;
  for (const char* t : kCore) {
    if (!file_is_executable(libexec_dir + "/" + t)) {
      all_ok = false;
      missing.push_back(t);
    }
  }
  std::cout << "tool: kd-mummer4\n";
  std::cout << "codename: BeagleMUM\n";
  std::cout << "version: " << KD_MUMMER4_VERSION << "\n";
  std::cout << "upstream: mummer4/mummer " << PACKAGE_VERSION << "\n";
#if defined(__aarch64__) || defined(__arm64__)
  std::cout << "arch: aarch64\n";
#elif defined(__x86_64__) || defined(_M_X64)
  std::cout << "arch: x86_64\n";
#else
  std::cout << "arch: portable\n";
#endif
#ifdef _OPENMP
  std::cout << "openmp_compiled: yes\n";
#else
  std::cout << "openmp_compiled: no\n";
#endif
  std::cout << "threading: std::thread+pthread\n";
  std::cout << "cpu_cores: " << detect_cpu_cores() << "\n";
  std::cout << std::fixed << std::setprecision(1)
            << "total_ram_mib: " << (static_cast<double>(detect_ram_bytes()) / (1024.0 * 1024.0)) << "\n";
  std::cout << "libexec_tools_ok: " << (all_ok ? "yes" : "no") << "\n";
  if (!missing.empty()) {
    std::cout << "missing_tools:";
    for (const auto& m : missing) std::cout << " " << m;
    std::cout << "\n";
  }
  return all_ok ? 0 : 1;
}

void print_usage(const std::string& prog) {
  std::cerr
      << "kd-mummer4 " << KD_MUMMER4_VERSION << " (BeagleMUM, upstream mummer " << PACKAGE_VERSION << ")\n"
      << "Usage:\n"
      << "  " << prog << " --doctor\n"
      << "  " << prog << " --version\n"
      << "  " << prog << " <subcommand> [--memory-budget SIZE] [args...]\n"
      << "  kd-nucmer [--memory-budget SIZE] [nucmer options...] <ref.fa> <qry.fa>\n"
      << "\n"
      << "Subcommands:\n"
      << "  nucmer, promer, mummer, delta-filter, show-coords, show-snps,\n"
      << "  show-diff, show-aligns, show-tiling, dnadiff, mummerplot,\n"
      << "  delta2vcf, repeat-match, annotate, combineMUMs, exact-tandems\n"
      << "\n"
      << "Kairyu-DNA options:\n"
      << "  --memory-budget SIZE  Advisory RAM budget (e.g. 256M, 4G) bounding\n"
      << "                        nucmer --batch suffix-array size and -t threads\n"
      << "  --doctor              Print build, threading, host, and tool checks\n"
      << "  --version             Print kd-mummer4 and upstream MUMmer versions\n";
}

}  // namespace

int main(int argc, char* argv[]) {
  const std::string invoked = basename_of(argc > 0 && argv[0] ? argv[0] : "kd-mummer4");
  const std::string exe_dir = resolve_exe_dir(argc > 0 ? argv[0] : nullptr);
  const std::string libexec_dir = find_libexec_dir(exe_dir);

  std::string subcmd;
  int arg_start = 1;

  if (invoked.rfind("kd-", 0) == 0 && invoked != "kd-mummer4") {
    std::string candidate = invoked.substr(3);
    if (is_valid_subcommand(candidate)) {
      subcmd = candidate;
    }
  }

  if (subcmd.empty()) {
    if (argc < 2) {
      print_usage(invoked);
      return 1;
    }
    std::string first = argv[1];
    if (first == "--doctor") {
      return print_doctor(libexec_dir);
    }
    if (first == "--version" || first == "-V") {
      std::cout << "kd-mummer4 " << KD_MUMMER4_VERSION << " (mummer " << PACKAGE_VERSION << ")\n";
      return 0;
    }
    if (first == "--help" || first == "-h") {
      print_usage(invoked);
      return 0;
    }
    if (!is_valid_subcommand(first)) {
      std::cerr << "[ERROR] unknown kd-mummer4 subcommand '" << first << "'\n";
      print_usage(invoked);
      return 1;
    }
    subcmd = first;
    arg_start = 2;
  } else {
    // Handle top-level --doctor or --version when called via kd-nucmer, etc.
    for (int i = arg_start; i < argc; ++i) {
      std::string a = argv[i];
      if (a == "--") break;
      if (a == "--doctor") {
        return print_doctor(libexec_dir);
      }
      if (a == "--version" && argc == 2) {
        std::cout << "kd-mummer4 " << KD_MUMMER4_VERSION << " (mummer " << PACKAGE_VERSION << ")\n";
        return 0;
      }
    }
  }

  // Extract optional --memory-budget while preserving all other flags verbatim
  bool has_budget = false;
  std::string budget_str;
  std::vector<std::string> pass_args;
  bool seen_ddash = false;

  for (int i = arg_start; i < argc; ++i) {
    std::string a = argv[i];
    if (seen_ddash) {
      pass_args.push_back(a);
      continue;
    }
    if (a == "--") {
      seen_ddash = true;
      pass_args.push_back(a);
      continue;
    }
    if (a == "--memory-budget") {
      if (i + 1 >= argc) {
        std::cerr << "[ERROR] --memory-budget requires a size argument (e.g. 256M, 4G)\n";
        return 1;
      }
      has_budget = true;
      budget_str = argv[++i];
      continue;
    }
    if (a.rfind("--memory-budget=", 0) == 0) {
      has_budget = true;
      budget_str = a.substr(std::strlen("--memory-budget="));
      continue;
    }
    pass_args.push_back(a);
  }

  std::vector<std::string> injected_args;
  if (has_budget) {
    uint64_t budget_bytes = 0;
    if (!parse_mem_budget(budget_str.c_str(), &budget_bytes)) {
      std::cerr << "[ERROR] invalid --memory-budget value '" << budget_str << "'\n";
      return 1;
    }
    unsigned int cores = detect_cpu_cores();
    unsigned int max_t = static_cast<unsigned int>(budget_bytes / (256ULL << 20));
    if (max_t < 1) max_t = 1;
    if (max_t > cores) max_t = cores;
    if (max_t > 8) max_t = 8;

    if (subcmd == "nucmer") {
      bool user_batch = false;
      bool user_threads = false;
      bool sam_mode = false;
      for (size_t i = 0; i < pass_args.size(); ++i) {
        const std::string& a = pass_args[i];
        if (a == "--") break;
        if (a == "--batch" || a.rfind("--batch=", 0) == 0) user_batch = true;
        if (a == "-t" || a == "--threads" || a.rfind("--threads=", 0) == 0 ||
            (a.size() > 2 && a[0] == '-' && a[1] == 't' && std::isdigit(static_cast<unsigned char>(a[2])))) {
          user_threads = true;
        }
        if (a == "--sam-short" || a.rfind("--sam-short=", 0) == 0 ||
            a == "--sam-long" || a.rfind("--sam-long=", 0) == 0) {
          sam_mode = true;
        }
      }
      // Suffix array uses ~18 bytes per reference base; cap batch to 55% of budget
      uint64_t batch_bases = static_cast<uint64_t>(static_cast<double>(budget_bytes) * 0.55 / 18.0);
      if (batch_bases < 500000ULL) batch_bases = 500000ULL;
      if (batch_bases > 2000000000ULL) batch_bases = 2000000000ULL;

      if (!user_batch && !sam_mode) {
        injected_args.push_back("--batch");
        injected_args.push_back(std::to_string(batch_bases));
      }
      if (!user_threads) {
        injected_args.push_back("-t");
        injected_args.push_back(std::to_string(max_t));
      }
      std::ostringstream oss;
      oss << std::fixed << std::setprecision(1)
          << "[M::kd_mummer4_budget] advisory budget="
          << (static_cast<double>(budget_bytes) / (1024.0 * 1024.0)) << " MiB (nucmer): ";
      if (sam_mode && !user_batch) {
        oss << "--batch skipped (SAM header mode), ";
      } else if (user_batch) {
        oss << "--batch (user), ";
      } else {
        oss << "--batch " << batch_bases << ", ";
      }
      if (user_threads) {
        oss << "-t (user)\n";
      } else {
        oss << "-t " << max_t << "\n";
      }
      std::cerr << oss.str();
    } else if (subcmd == "mummer") {
      bool user_qthreads = false;
      for (const auto& a : pass_args) {
        if (a == "--") break;
        if (a == "-qthreads" || a == "--qthreads") user_qthreads = true;
      }
      if (!user_qthreads) {
        injected_args.push_back("-qthreads");
        injected_args.push_back(std::to_string(max_t));
      }
      std::cerr << std::fixed << std::setprecision(1)
                << "[M::kd_mummer4_budget] advisory budget="
                << (static_cast<double>(budget_bytes) / (1024.0 * 1024.0))
                << " MiB (mummer): -qthreads " << (user_qthreads ? "(user)" : std::to_string(max_t)) << "\n";
    } else {
      std::cerr << std::fixed << std::setprecision(1)
                << "[M::kd_mummer4_budget] advisory budget="
                << (static_cast<double>(budget_bytes) / (1024.0 * 1024.0))
                << " MiB (" << subcmd << ")\n";
    }
  }

  const std::string target_path = libexec_dir + "/" + subcmd;
  if (!file_is_executable(target_path)) {
    std::cerr << "[ERROR] missing kd-mummer4 tool binary: " << target_path << "\n";
    return 1;
  }

  // Prepend libexec_dir to PATH so helper scripts find bundled tools cleanly
  const char* old_path = std::getenv("PATH");
  std::string new_path = libexec_dir + (old_path && *old_path ? (std::string(":") + old_path) : "");
  setenv("PATH", new_path.c_str(), 1);

  std::vector<char*> exec_argv;
  exec_argv.push_back(const_cast<char*>(target_path.c_str()));
  for (auto& s : injected_args) exec_argv.push_back(const_cast<char*>(s.c_str()));
  for (auto& s : pass_args) exec_argv.push_back(const_cast<char*>(s.c_str()));
  exec_argv.push_back(nullptr);

  execv(target_path.c_str(), exec_argv.data());
  std::perror("execv");
  return 127;
}
