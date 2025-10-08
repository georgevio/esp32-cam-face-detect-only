import numpy as np
from PIL import Image
import os

# --- Configuration ---
# Set the path to the folder containing your .raw files
INPUT_FOLDER = "output_frames"  # <-- adapt to folder
# folder to save the converted .png files
OUTPUT_FOLDER = "raw2png" # <-- adapt to folder

IMAGE_WIDTH = 320
IMAGE_HEIGHT = 240
# Set to True if OPTIMIZED_BIG_ENDIAN_OUTPUT is true in your C++ code
IS_BIG_ENDIAN = True 

def convert_raw_to_png(raw_path, output_path, width, height, big_endian):
    """
    Reads a 16-bit RGB565 raw image file and converts it to a PNG.
    """
    # Define the data type for 16-bit integers based on endianness
    dt = np.dtype(np.uint16).newbyteorder('>' if big_endian else '<')
    
    # Read the raw file into a numpy array
    img_array_1d = np.fromfile(raw_path, dtype=dt)
    
    # Validate the file size against the expected dimensions
    if img_array_1d.size != width * height:
        print(f"  [!] Skipping {os.path.basename(raw_path)}: Size mismatch.")
        return

    # Reshape the 1D array into a 2D image
    img_array_2d = img_array_1d.reshape((height, width))

    # Create an empty 3-channel (RGB888) image array
    rgb888_array = np.zeros((height, width, 3), dtype=np.uint8)

    # Extract R, G, B channels from the RGB565 data and scale them to 8-bit
    # The bitwise operations are based on your C++ BGR order.
    rgb888_array[..., 0] = (img_array_2d & 0x1F) << 3           # Red channel
    rgb888_array[..., 1] = ((img_array_2d >> 5) & 0x3F) << 2    # Green channel
    rgb888_array[..., 2] = ((img_array_2d >> 11) & 0x1F) << 3   # Blue channel
    
    # Create a Pillow image from the RGB888 numpy array
    image = Image.fromarray(rgb888_array, 'RGB')
    
    # Save the image as a PNG file
    image.save(output_path)
    print(f"  -> Converted and saved to: {os.path.basename(output_path)}")

def process_folder(input_dir, output_dir):
    """
    Scans an input directory for .raw files and converts them,
    saving the results in an output directory.
    """
    # Check if the input directory exists
    if not os.path.isdir(input_dir):
        print(f"Error: Input folder not found at '{input_dir}'")
        return

    # Create the output directory if it doesn't exist
    os.makedirs(output_dir, exist_ok=True)
    
    print(f"Scanning for .raw files in: '{input_dir}'...")
    
    # Loop through all files in the input directory
    for filename in os.listdir(input_dir):
        if filename.lower().endswith(".raw"):
            # Construct the full path for the input and output files
            input_path = os.path.join(input_dir, filename)
            output_filename = os.path.splitext(filename)[0] + ".png"
            output_path = os.path.join(output_dir, output_filename)
            
            # Call the conversion function
            convert_raw_to_png(input_path, output_path, IMAGE_WIDTH, IMAGE_HEIGHT, IS_BIG_ENDIAN)
            
    print("\nProcessing complete.")

# --- Main execution ---
if __name__ == "__main__":
    process_folder(INPUT_FOLDER, OUTPUT_FOLDER)