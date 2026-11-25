idf_component_register(
    SRCS
        "src/encoding/UTF8.cpp"
        "src/translation/BasicBrailleTranslator.cpp"
        "src/serialization/JSONSerializer.cpp"
        "src/pipeline/TextToBraillePipeline.cpp"
    INCLUDE_DIRS "include"
    REQUIRES braille_core
)
