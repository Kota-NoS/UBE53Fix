# UBE53Fix 1.0.0

Use VS 2022 x64 Native Tools, CMake and Ninja. Supply a CommonLibSSE-NG 10.1.0 bundle built with SE, AE and VR enabled, including include/, extern/openvr/headers, lib/CommonLibSSE.lib and lib/openvr_api.lib. Use a matching x64-windows-static-md vcpkg prefix with spdlog, fmt and directxtk. The bundle ABI includes VR. The plugin accepts only Windows 1.5.97, 1.6.640, 1.6.1170, 1.6.1179 and 1.7.104. VR is rejected.

    cmake -S . -B build -G Ninja -DCMAKE_POLICY_DEFAULT_CMP0141=NEW -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded -DCMAKE_BUILD_TYPE=Release -DCOMMONLIB_BUNDLE=PATH_TO_BUNDLE -DCMAKE_PREFIX_PATH=PATH_TO_PREFIX
    cmake --build build
    ctest --test-dir build --output-on-failure

Place the DLL beside UBE53Fix.ini under SKSE/Plugins. Tests cover the decision predicates. MeshTest also accepts NIF paths and prints hexadecimal masks. Game validation is required.

Uses Windows SDK XmlLite and Shlwapi. MeshTest --audit xml-map.txt nif-list.txt accepts one Data-relative XML path|absolute file path per line and one absolute NIF path per line respectively. Output columns are usable mask, partial mask, status, helper count, hold count and details. Numbers are hexadecimal. The DLL reads files via MO2's Data directory. Only a confirmed collision helper can exempt an unsupported skin from the hold decision. Valid partition bits are always retained.
Optional local mesh check using the single-slot 53 accessory and the 32/34/38/53 torso record layout (hexadecimal output)
    build/StructureTest.exe --merged32 upper_0.nif upper_1.nif stocking_0.nif stocking_1.nif

CacheTest accepts an optional loose Data root ending in a backslash followed by Data-relative _1.nif paths. For each complete pair it compares retained facts against direct reads and verifies that the second lookup performs zero file reads. The direct verification reads are outside the cache counters.

## Runtime checks

Pass -DADDRESS_LIBRARY_DIR="PATH_TO_SKSE_PLUGINS" at configure time to add five local database tests. The directory should contain version-1-5-97-0.bin and versionlib-{1-6-640,1-6-1170,1-6-1179,1-7-104}-0.bin. These files are not included.
RuntimeTest runs against the built DLL's exports. It calls Query with mock input and only exercises rejected Load calls. For each database, a separate test process uses the CommonLib mock module and real database reader to resolve IDs for partition visibility, ragdoll state, 3D update and BSDismemberSkinInstance RTTI. No game functions are called. Verify SKSE initialization, engine behavior and optional plugins inside each game before claiming in-game compatibility.

## Dependency sources
The release DLL uses the OverlayTest2 build identifier. Extract the source archive to a short path. The compiler and Windows SDK are external prerequisites.
Dependencies contains the CommonLibSSE-NG 10.1.0 library sources with OpenVR under extern/openvr, plus the fmt, spdlog and DirectXTK source trees from the vcpkg build. Use the static-md triplet and external fmt for spdlog. To build the CommonLib bundle locally, build the x64 OpenVR API library and put openvr_api.lib under extern/openvr/lib/win64. Configure CommonLib with BUILD_TESTS=OFF and COMMONLIB_PREBUILT=OFF and all three runtime options enabled. Copy the resulting CommonLibSSE.lib and openvr_api.lib into the bundle lib folder with the header directories listed above. Upstream test assets are omitted. The delivered plugin was built with a prebuilt CommonLib bundle. Rebuilding that bundle from these sources has not been tested.

