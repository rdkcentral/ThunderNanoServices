# Defined here, before the plugin folders, so the client (added first) and the server share one default endpoint.
set(PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR "/tmp/privatecomrpctest"
    CACHE STRING "Private COM-RPC communicator endpoint for PrivateComRPCTest (also the default for PrivateComRPCClient)")

add_subdirectory(PrivateComRPCClient)
add_subdirectory(PrivateComRPCTestPlugin)
