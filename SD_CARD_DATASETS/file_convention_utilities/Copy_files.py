import os
import random
import shutil

SOURCE_FOLDER = 'AI-Pics'
DESTINATION_FOLDER = '.' # copy all selected images to the current folder!
MAX_IMAGES = 500 # how many images to collect. they will be ~50KB each later

if not os.path.isdir(SOURCE_FOLDER):
    print(f" Folder '{SOURCE_FOLDER}' not found.")
    print("is AI-Pics folder here?")
else:
    print(f"Start picking up photos from '{SOURCE_FOLDER}'...")
    
    copied_count = 0
    
    # Get subdirectories and sort them 
    try:
        subdirectories = sorted(os.listdir(SOURCE_FOLDER))
    except FileNotFoundError:
        subdirectories = []

    for folder_name in subdirectories:
        # stop up to maximum images chosen (500?)
        if copied_count >= MAX_IMAGES:
            print(f"\FINISHED {MAX_IMAGES} pictures.")
            break

        # All folders in the database are numerical start from 100000
        if folder_name.isdigit():
            current_folder_path = os.path.join(SOURCE_FOLDER, folder_name)

            # total 5 image files in every numerical folder above
            image_files = ['0.png', '1.png', '2.png', '3.png', '4.png']
            
            # select randomly one file 0-4
            random_image_name = random.choice(image_files)
            source_path = os.path.join(current_folder_path, random_image_name)

            if os.path.exists(source_path):
                # Create filename, e.g., "100000_3.png"
                base_name, extension = os.path.splitext(random_image_name)
                new_filename = f"{folder_name}_{base_name}{extension}"
                destination_path = os.path.join(DESTINATION_FOLDER, new_filename)

                # Copy file to destination
                try:
                    shutil.copy2(source_path, destination_path)
                    print(f"({copied_count + 1}/{MAX_IMAGES}) Copied '{new_filename}'")
                    copied_count += 1
                except Exception as e:
                    print(f"Error: {e}")
            else:
                print(f"File '{random_image_name}' not exist in folder '{folder_name}'.")

    print(f"\nFINISHED. Total images: {copied_count}")