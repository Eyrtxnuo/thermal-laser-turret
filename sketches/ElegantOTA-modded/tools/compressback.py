import gzip

def gzippa(html_file_path):
    try:
        with open(html_file_path, 'r', encoding='utf-8') as f:
            html_content = f.read()
        compressed_data = gzip.compress(html_content.encode('utf-8'))
        byte_array = list(compressed_data)
        print(f"const uint8_t ELEGANT_HTML[{len(byte_array)}] PROGMEM = {{")
        for byte in byte_array:
            print(f"{byte},", end="")
        print("\n};")
    except Exception as e:
        print(f"An error occurred: {e}")

# Example usage: Replace 'your_file.html' with the path to your HTML file
if __name__ == "__main__":
    gzippa('webpage.html')