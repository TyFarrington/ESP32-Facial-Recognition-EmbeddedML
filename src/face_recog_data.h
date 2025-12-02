#ifndef FACE_RECOGNITION_DATA_H
#define FACE_RECOGNITION_DATA_H

// Quantization parameters for embedding model
#define INPUT_SCALE 0.003921568859368563f
#define INPUT_ZERO_POINT -128
#define OUTPUT_SCALE 0.00390625f
#define OUTPUT_ZERO_POINT -128

// Classification threshold for face recognition
// This represents the minimum probability (0-1) required to classify as "your face"
// From classification_quantization_params.json: classification_threshold
#define THRESHOLD 0.9393939393939394f
const float similarity_threshold = THRESHOLD;

#endif // FACE_RECOGNITION_DATA_H

// -13, 4, 5, 4, -13, 17, -13, 7, 
// -17, -5, -7, 11, 16, -9, -11, -9, 
// 4, -13, -8, -13, -13, -16, 11, 12, 
// -8, -16, -17, -16, -13, -9, 8, -3, 
// 8, 16, -13, 8, 1, 17, 4, 12, 
// 8, 13, -9, -17, 5, -3, -5, 13, 
// -11, -17, 8, -21, -7, 0, -13, 11, 9, 
// -9, -20, -16, -11, -4, 14, -5, -8, 
// 12, -9, -16, 9, -14, -4, -3, -11, 
// 16, 11, 11, -11, -7, 8, 12, -4, 
// 11, 14, 8, 4, 16, 18, -12, -16, 
// -17, 17, 9, 13, 11, -1, 4, -13, 
// -8, 13, 9, 14, 12, 14, 16, -17, 
// 9, 0, -13, -9, 7, 4, -18, 
// 5, -13, 3, 8, 13, 13, -1, 
// 8, 12, -16, 3, 5, -7, -8, -9, 14

// -4, 19, 12, 6, -7, -3, 2, -18,      
//     1, 22, 1, 10, -10, 0, 10, 0,        
//     0, 6, -5, 2, -13, -2, -8, 1,        
//     13, -4, 6, -4, 7, 9, -9, 23,        
//     -5, -5, 5, -8, 18, 11, -23, -3,
//     -3, -4, 19, -2, -15, -24, -12, -2,
//     11, 1, -13, 0, -9, 23, 0, 6,
//     -8, 2, 0, -9, -10, 16, -2, 18,
//     5, -5, 3, -5, -19, 1, 7, -23,
//     5, -3, -4, 8, 5, 23, 1, -2,
//     22, -7, -8, -2, -21, 6, 1, 9,
//     6, 2, 1, -20, -3, -7, 13, -12,
//     4, 15, 0, -14, -1, -10, 0, -13,
//     3, -3, -2, 1, -9, 1, -18, -3,
//     14, 6, -24, -12, 3, 10, 27, -9,
//     3, -5, -23, -1, -21, -19, 1, -1