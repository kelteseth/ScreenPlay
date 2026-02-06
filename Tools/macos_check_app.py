import os
import subprocess

def is_mach_o_binary(file_path):
    try:
        # Check if file is a Mach-O binary
        output = subprocess.check_output(['file', file_path]).decode('utf-8')
        return 'Mach-O' in output
    except subprocess.CalledProcessError:
        return False

def run_lipo_info(app_directory):
    for root, dirs, files in os.walk(app_directory):
        for file in files:
            file_path = os.path.join(root, file)
            if is_mach_o_binary(file_path):
                #print(f'Running lipo -info on: {file_path}')
                try:
                    lipo_output = subprocess.check_output(['lipo', '-info', file_path]).decode('utf-8')
                    #print(lipo_output)
                    if lipo_output.startswith('Non-fat'):
                        out = lipo_output.replace("\n","")
                        print(f"❌ {out}")
                    # else:
                    #     print(f"✅ {file_path}")
                except subprocess.CalledProcessError as e:
                    print(f'Error running lipo -info on {file_path}: {e}')

# Replace this with the path to your .app directory
app_directory = '/Users/eliassteurer/Code/Qt/ScreenPlay/ScreenPlay/build-64-osx-universal-release/bin/ScreenPlay.app'
run_lipo_info(app_directory)
