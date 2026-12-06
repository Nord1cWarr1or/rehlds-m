# A JSON for Modern C++ library.
# The release archive is fetched instead of the git repository: the repository
# history is several hundred megabytes, the archive is about 100 kilobytes.
FetchContent_Declare(
  NlohmannJson
  URL      https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)

set(JSON_BuildTests OFF CACHE INTERNAL
  "Build NlohmannJson unit tests." FORCE
)
set(JSON_Install OFF CACHE INTERNAL
  "Generate and install NlohmannJson target." FORCE
)
set(JSON_MultipleHeaders OFF CACHE INTERNAL
  "Use non-amalgamated version of the library." FORCE
)
