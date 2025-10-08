from PIL import Image
import os

for filename in os.listdir():
    if filename.lower().endswith('.jpeg'):
        # Open JPEG image
        with Image.open(filename) as img:
            # Convert and save as PNG
            png_filename = os.path.splitext(filename)[0] + '.png'
            img.save(png_filename, format='PNG')

print("Conversion ended :)")
