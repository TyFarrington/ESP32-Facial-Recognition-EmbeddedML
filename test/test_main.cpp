#include <unity.h>
#include <Arduino.h>

void setUp(void) {
    // Set up test environment before each test
}

void tearDown(void) {
    // Clean up after each test
}

void test_example(void) {
    // Example test - always passes
    TEST_ASSERT_TRUE(true);
}

void setup() {
    // Wait for serial monitor to connect
    delay(2000);
    
    UNITY_BEGIN();
    
    // Run tests
    RUN_TEST(test_example);
    
    UNITY_END();
}

void loop() {
    // Empty - tests run once in setup()
}

