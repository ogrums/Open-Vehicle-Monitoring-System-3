set(srcs)
set(include_dirs)

if (CONFIG_OVMS_VEHICLE_VECTRIXVX1)
  list(APPEND srcs "src/vehicle_vectrixvx1.cpp" "src/vv_battmon.cpp" "src/vv_can.cpp" "src/vv_metrics.cpp" "src/vv_web.cpp")
  list(APPEND include_dirs "src")
endif ()

# requirements can't depend on config
idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS ${include_dirs}
                       PRIV_REQUIRES "main"
                       WHOLE_ARCHIVE)
