# aria_add_demo(<name> [公开组件...])，默认使用 aria::runtime。
# binding 和各适配器已传递依赖 runtime，不要在它们之前重复链接静态库。
function(aria_add_demo name)
  add_executable(${name} ${name}/main.cpp)
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  if(ARGC EQUAL 1)
    target_link_libraries(${name} PRIVATE aria::runtime)
  else()
    target_link_libraries(${name} PRIVATE ${ARGN})
  endif()
  set(aria_tutorial_demo_targets ${aria_tutorial_demo_targets} ${name} PARENT_SCOPE)
  if(BUILD_TESTING)
    if(name MATCHES "^ch15_(qt6|http)$")
      add_test(NAME ${name} COMMAND ${name} --smoke)
    else()
      add_test(NAME ${name} COMMAND ${name})
    endif()
    set_tests_properties(${name} PROPERTIES TIMEOUT 30)
    if(name STREQUAL "ch15_qt6")
      set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
  endif()
endfunction()

# ---- 第一阶段：入门 ----
aria_add_demo(ch01_bill)
aria_add_demo(ch02_hello)
aria_add_demo(ch03_property)

# ---- 第二阶段：响应式核心 ----
aria_add_demo(ch04_computed)
aria_add_demo(ch05_batch)
aria_add_demo(ch06_subscription)
aria_add_demo(ch07_pitfalls)
aria_add_demo(ch08_command)

# ---- 第三阶段：集合与表单 ----
aria_add_demo(ch09_list)
aria_add_demo(ch10_derived)
aria_add_demo(ch11_reconcile)
aria_add_demo(ch12_validation)

# ---- 第四阶段：架构与适配 ----
aria_add_demo(ch13_viewmodel aria::binding)
aria_add_demo(ch14_binding aria::binding)

# 第 15 章有 Qt6 与 HTTP 两个示例, 需要额外的框架模块, 默认跳过。
if(ARIA_TUTORIAL_QT6)
  aria_add_demo(ch15_qt6 aria::qt6)
  message(STATUS "AriaTutorial: 第 15 章 Qt6 示例已启用")
else()
  message(STATUS "AriaTutorial: 跳过 ch15_qt6 -- 需要 -DARIA_TUTORIAL_QT6=ON 且本机有 Qt6")
endif()

if(ARIA_TUTORIAL_HTTP)
  aria_add_demo(ch15_http aria::http)
  message(STATUS "AriaTutorial: 第 15 章 HTTP 示例已启用")
else()
  message(STATUS "AriaTutorial: 跳过 ch15_http -- 需要 -DARIA_TUTORIAL_HTTP=ON")
endif()

aria_add_demo(ch16_adapter aria::binding)

# ---- 第五阶段：精通 ----
aria_add_demo(ch17_async)
aria_add_demo(ch18_diagnostics)
aria_add_demo(ch19_testing)
aria_add_demo(ch20_ecosystem aria::binding)

aria_tutorial_deploy_windows_runtime(${aria_tutorial_demo_targets})
aria_tutorial_stage_licenses(${aria_tutorial_demo_targets})
