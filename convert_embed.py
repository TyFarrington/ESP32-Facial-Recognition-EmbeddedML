import numpy as np

# Load the numpy files
reference_embedding = np.load('reference_embedding_int8.npy')
similarity_threshold = np.load('similarity_threshold.npy')

# Convert reference embedding to C array
print("Reference Embedding (int8 array):")
print(f"// Shape: {reference_embedding.shape}")
print(f"const float reference_embedding[{reference_embedding.size}] = {{")
for i, val in enumerate(reference_embedding.flatten()):
    if i % 8 == 0:
        print("    ", end="")
    print(f"{val}", end="")
    if i < reference_embedding.size - 1:
        print(", ", end="")
    if (i + 1) % 8 == 0:
        print()
print("\n};")

# Convert threshold to C constant
print(f"\n// Similarity threshold for face recognition")
print(f"const float similarity_threshold = {similarity_threshold[0]:.8f}f;")