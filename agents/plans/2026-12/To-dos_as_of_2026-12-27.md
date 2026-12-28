To-dos as of 2026-12-27:
[x] update header specification to include new parameters, to include but limited to:
   - if auto, which was selected
   - if mean, what the size was
   - any additional things needed to configure exactly as is
[x] add 32 and 64 bit support
[x] add support for timespec (i.e. a vector of timespecs as tv_sec and tv_nsec)
[x] update benchmark plotting to use Matplotlib
[x] stop committing plots under benchmarks and purge old ones for space
[x] implement paeth predictor as option (an alternative to PIXELL)
[x] test the 2x2 and 9x9 fixed predictors of: https://doi.org/10.1088/1538-3873/ae54ca / https://github.com/xavifeme00/Astronomy-Compressor?utm_source=chatgpt.com.  I think these are also mainly alternatives to PIXELL
[x] add the https://doi.org/10.1088/1538-3873/ae54ca codec as a benchmark
   - add other relevant codecs they used for comparison as benchmarks
[x] add xz as a backend, and also include xz in the benchmarks
   - may need to check if install needed.
[x] check test coverage
   - goal is 100% function and line coverage
   - implement additional tests as needed
[x] switch test doxygen documentation to the method used in mxlib and MagAO-X
   - See those AGENTS.md and examples in code
   - update this repo's AGENTS.md as needed
[x] create a c++ class wrapper for xrif, called something like xrif
   - hide handle creation, etc, in c'tor and d'tor
   - functions have same name, without the xrif_ prefix. so xrif_do_something(handle, args) becomes xrif_instance.do_something(args).
   

