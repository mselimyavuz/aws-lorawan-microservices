import os
from pathlib import Path
from dotenv import dotenv_values

def ensure_paths_exist(env_file_path: str = ".env"):
    """
    Parses a .env file and ensures that the files/directories specified 
    by certain keys (e.g., ending in _FILE or _PATH) are created.
    """
    print(f"Analyzing configuration from: {env_file_path}")
    
    # 1. Load the values from the .env file directly into a dictionary
    #    (Note: Using dotenv_values() instead of load_dotenv() prevents 
    #    modifying the system environment, allowing for selective processing).
    config = dotenv_values(env_file_path)
    
    file_creation_count = 0
    
    # 2. Iterate through the loaded configuration items
    for key, value in config.items():
        # Check if the key suggests a file or path, and that the value is not empty
        if value and (key.endswith("_FILE") or key.endswith("_PATH")):
            
            # Use pathlib for robust path manipulation
            # os.path.expanduser handles the '~' (home directory) shortcut cross-platform
            path_str = os.path.expanduser(value)
            target_path = Path(path_str)
            
            # For a file (e.g., LOG_FILE), we need its parent directory to exist first.
            if key.endswith("_FILE"):
                # 3. Create the parent directory (mkdir -p equivalent)
                parent_dir = target_path.parent
                if not parent_dir.exists():
                    parent_dir.mkdir(parents=True, exist_ok=True)
                    print(f"  > Created directory: {parent_dir}")
                
                # 4. Create an empty file (touch equivalent)
                if not target_path.exists():
                    try:
                        target_path.touch(exist_ok=True)
                        print(f"  [FILE OK] Created/Touched: {target_path.name}")
                        file_creation_count += 1
                    except OSError as e:
                        print(f"  [ERROR] Could not touch file {target_path}: {e}")

            # For a path (e.g., DATA_PATH), we assume it's a directory
            elif key.endswith("_PATH"):
                # 3. Create the directory recursively (mkdir -p equivalent)
                if not target_path.exists():
                    target_path.mkdir(parents=True, exist_ok=True)
                    print(f"  [DIR OK] Created directory: {target_path}")
                    file_creation_count += 1
                    
    print(f"\nInitialization complete. Total paths created/touched: {file_creation_count}")


if __name__ == "__main__":
    ensure_paths_exist()
