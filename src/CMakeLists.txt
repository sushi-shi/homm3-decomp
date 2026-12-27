homm3_image(h3ccmped PROGRAM h3ccmped.exe SIZE 1212416 SHA256 93e98214c1d21d320281f3ef6b8db5bb2ab5a1056b84bf0cf34815d01f7533c1)
homm3_image(h3maped PROGRAM h3maped.exe SIZE 2134016 SHA256 4480fba145c9f885942cc668d4bce430fe39c0fa482d1a6e58f96318ab857a37)

add_subdirectory(Platform/Editors Platform)
add_subdirectory(ResourceManager)
add_subdirectory(../vendor/victor-4.11 Victor)
add_subdirectory(../vendor/zlib-1.1.3 zlib)
add_subdirectory(CampaignEditor)
add_subdirectory(Editor)
