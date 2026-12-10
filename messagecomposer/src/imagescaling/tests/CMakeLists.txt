# SPDX-License-Identifier: CC0-1.0
# SPDX-FileCopyrightText: none
add_executable(
    imagescaling_gui
    imagescaling_gui.cpp
    imagescaling_gui.h
)
target_link_libraries(
    imagescaling_gui
    KPim6::MessageComposer
    KF6::I18n
)
