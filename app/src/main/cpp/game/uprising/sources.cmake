# Shared by the Android build and the desktop build
set(UPRISING_NET_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/net/Bytes.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/UdpSocket.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/Packet.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/Acks.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/Reliable.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/Players.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/JoinPacket.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/Connection.cpp
    ${CMAKE_CURRENT_LIST_DIR}/net/Finder.cpp
)
# The rules and both sides of the game: no window needed
set(UPRISING_GAME_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/sim/Map.cpp
    ${CMAKE_CURRENT_LIST_DIR}/sim/Player.cpp
    ${CMAKE_CURRENT_LIST_DIR}/game/Protocol.cpp
    ${CMAKE_CURRENT_LIST_DIR}/game/HostGame.cpp
    ${CMAKE_CURRENT_LIST_DIR}/game/ClientGame.cpp
)
# Drawing, with raylib
set(UPRISING_VIEW_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/view/View.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/TouchStick.cpp
    ${CMAKE_CURRENT_LIST_DIR}/view/App.cpp
)
