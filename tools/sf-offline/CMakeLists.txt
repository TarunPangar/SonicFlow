add_executable(sf-offline main.c)
target_link_libraries(sf-offline PRIVATE sonicflow_engine_internal PkgConfig::SNDFILE m)
sf_basic_warnings(sf-offline)
