cmake_minimum_required(VERSION 3.10)
project(zdash_agent C)

set(CMAKE_C_STANDARD 99)
add_executable(zdash-agent
    src/main.c
    src/collector_cpu.c
    src/collector_mem.c
    src/collector_disk.c
    src/collector_net.c
    src/collector_host.c
    src/json_builder.c
    src/http_post.c
    src/config.c
)

target_include_directories(zdash-agent PRIVATE src)
