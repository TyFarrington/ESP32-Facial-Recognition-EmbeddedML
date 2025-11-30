/**
 * Compute cosine similarity between two INT8 embeddings
 * This is more efficient than converting to float
 */
float cosine_similarity_int8(const int8_t* embedding1, const int8_t* embedding2, int dim) {
    int32_t dot_product = 0;
    int32_t norm1 = 0;
    int32_t norm2 = 0;
    
    for (int i = 0; i < dim; i++) {
        dot_product += (int32_t)embedding1[i] * (int32_t)embedding2[i];
        norm1 += (int32_t)embedding1[i] * (int32_t)embedding1[i];
        norm2 += (int32_t)embedding2[i] * (int32_t)embedding2[i];
    }
    
    // Compute cosine similarity
    float norm1_sqrt = sqrtf((float)norm1);
    float norm2_sqrt = sqrtf((float)norm2);
    
    if (norm1_sqrt == 0.0f || norm2_sqrt == 0.0f) {
        return 0.0f;
    }
    
    return (float)dot_product / (norm1_sqrt * norm2_sqrt);
}

/**
 * Verify if the captured face matches the reference face
 * Works directly with INT8 quantized embeddings
 */
bool verify_face_int8(const int8_t* captured_embedding_int8) {
    float similarity = cosine_similarity_int8(
        captured_embedding_int8, 
        reference_embedding_int8, 
        EMBEDDING_DIM
    );
    
    Serial.printf("Similarity: %.4f (threshold: %.4f)\n", 
                  similarity, similarity_threshold);
    
    return similarity >= similarity_threshold;
}

/**
 * Alternative: Dequantize and compare (if you prefer float comparison)
 */
bool verify_face_dequantized(const int8_t* captured_embedding_int8) {
    // Dequantize captured embedding
    float captured_embedding_float[EMBEDDING_DIM];
    for (int i = 0; i < EMBEDDING_DIM; i++) {
        captured_embedding_float[i] = 
            ((float)captured_embedding_int8[i] - EMBEDDING_OUTPUT_ZERO_POINT) * EMBEDDING_OUTPUT_SCALE;
    }
    
    // Dequantize reference embedding
    float reference_embedding_float[EMBEDDING_DIM];
    for (int i = 0; i < EMBEDDING_DIM; i++) {
        reference_embedding_float[i] = 
            ((float)reference_embedding_int8[i] - EMBEDDING_OUTPUT_ZERO_POINT) * EMBEDDING_OUTPUT_SCALE;
    }
    
    // Compute cosine similarity on float values
    float dot_product = 0.0f;
    float norm1 = 0.0f;
    float norm2 = 0.0f;
    
    for (int i = 0; i < EMBEDDING_DIM; i++) {
        dot_product += captured_embedding_float[i] * reference_embedding_float[i];
        norm1 += captured_embedding_float[i] * captured_embedding_float[i];
        norm2 += reference_embedding_float[i] * reference_embedding_float[i];
    }
    
    float similarity = dot_product / (sqrtf(norm1) * sqrtf(norm2));
    
    Serial.printf("Similarity: %.4f (threshold: %.4f)\n", 
                  similarity, similarity_threshold);
    
    return similarity >= similarity_threshold;
}