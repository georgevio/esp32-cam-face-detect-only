from PIL import Image, ImageOps
import os

# Folder with your images
folder_path = "3000-images-320X240"
target_size = (320, 240)

for filename in os.listdir(folder_path):
    if filename.lower().endswith(".png"):
        file_path = os.path.join(folder_path, filename)
        
        with Image.open(file_path) as img:
            # Preserve aspect ratio
            img.thumbnail(target_size, Image.Resampling.LANCZOS)

            
            # Create new image with black background
            new_img = Image.new("RGB", target_size, (0, 0, 0))
            
            # Center the resized image on the new canvas
            paste_position = (
                (target_size[0] - img.size[0]) // 2,
                (target_size[1] - img.size[1]) // 2
            )
            new_img.paste(img, paste_position)
            
            # Save back to original file (or change filename to keep both)
            new_img.save(file_path)

print("🎉 Done! Your images are resized and padded beautifully.")
