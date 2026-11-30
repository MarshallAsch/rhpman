build_lib_example(
  NAME rhpman-example
  SOURCE_FILES
    rhpman-example.cc
    simulation-params.cc
    simulation-area.cc
  LIBRARIES_TO_LINK
    ${librhpman}
    ${libnetanim}
    ${libspectrum}
    ${libpropagation}
)

set(rhpman_test_examples
    trigger-timeouts-example
    no-timeouts-example
    ping-count-example
    collisions-example
    no-collisions-example
    no-collisions-example-many
    single-node
    many-out-of-range-node
    stable-network-one-election-example
    battery-runtime-example
    low-battery-runtime-example
    stable-network-lookup-success-example
)

foreach(example ${rhpman_test_examples})
  build_lib_example(
    NAME ${example}
    SOURCE_FILES tests/${example}.cc
    LIBRARIES_TO_LINK ${librhpman}
  )
endforeach()
