// When Boost is compiled with BOOST_NO_EXCEPTIONS (the -fno-exceptions /
// noexcept variant used here, per ADR-004), Boost does NOT define
// boost::throw_exception -- the application must supply it. We abort, since in
// this code path an exception would mean an unrecoverable gzip/state error.
#include <cstdlib>
#include <exception>

#include <boost/throw_exception.hpp>

namespace boost {

void throw_exception(std::exception const& /*e*/) { std::abort(); }

void throw_exception(std::exception const& /*e*/,
                     boost::source_location const& /*loc*/) {
  std::abort();
}

}  // namespace boost
