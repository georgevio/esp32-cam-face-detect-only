import os

# Starting number for renaming. feel free to alter
counter = 100000

# should work in linux/windows
for filename in sorted(os.listdir()):
    if filename.lower().endswith('.jpeg'):
        new_name = f"{counter}.jpeg"
        os.rename(filename, new_name)
        counter += 1

print("Renaming done :)")
