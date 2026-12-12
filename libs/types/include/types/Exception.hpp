#ifndef SB_TYPES_EXCEPTION_HPP
#define SB_TYPES_EXCEPTION_HPP

#include <exception>
#include <string>

#include "types/Typename.hpp"

namespace sb::types {

template <typename T>
class Exception : public std::exception {
 public:
  Exception() : base_(std::string(sb::types::Typename<T>::get_sv()) + ": ") {}

  const char* what() const noexcept override { return base_.c_str(); }

  std::string base_;
};

}  // namespace sb::types

#endif  // SB_TYPES_EXCEPTION_HPP
