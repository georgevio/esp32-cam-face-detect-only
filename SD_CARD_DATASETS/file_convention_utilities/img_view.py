import numpy as np
from PIL import Image

width = 320
height = 240
#filename = "output_frames/100480_1.png_resized.rgb565"
filename = "output_frames/100014_1_optimized.raw"

with open(filename, 'rb') as f:
    data = f.read()

# Reshape the byte data to a numpy array for RGB565
# The data is stored as little-endian uint16 (2 bytes per pixel)
# We need to interpret it as RGB565 and then convert to 8-bit RGB
rgb565_array = np.frombuffer(data, dtype=np.uint16).reshape((height, width))

# Convert RGB565 to RGB888
# Extract R, G, B components
r = ((rgb565_array >> 11) & 0x1F) << 3
g = ((rgb565_array >> 5) & 0x3F) << 2
b = (rgb565_array & 0x1F) << 3

# Stack them to form an RGB image
rgb888_array = np.stack([r, g, b], axis=-1).astype(np.uint8)

# Create PIL Image
img = Image.fromarray(rgb888_array, 'RGB')
img.save(filename + ".png") # Save as a viewable PNG

print(f"Converted {filename} to {filename}.png")