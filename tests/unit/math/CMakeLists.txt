add_gtest(math_unit
  SOURCES
    vec3_unit.cpp
    aabb_unit.cpp
    matrix4_unit.cpp
    angle_unit.cpp
    scale_unit.cpp
    projection_unit.cpp
  LIBRARIES rgf::math
  PROPERTIES TIMEOUT ${rgf_unit_timeout}
)
