idf_component_register(SRCS "TM16xx.cpp" "TM1640.cpp" "TM16xxMatrix.cpp" "MatrixDisplay23x8.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES driver esp_timer esp_rom)