import serial
import base64
import io
from PIL import Image, ImageTk
import tkinter as tk
from tkinter import ttk, scrolledtext, filedialog
import re
import threading
import os
from datetime import datetime


class SerialImageViewer:
    """GUI application to display images received via serial port."""
    
    # Configuration
    SERIAL_PORT = '/dev/cu.usbmodem101' # Change as needed
    BAUD_RATE = 115200
    TIMEOUT = 1
    
    def __init__(self, root):
        self.root = root
        self.root.title("ESP32 Serial Image Viewer")
        self.root.geometry("1000x700")
        
        self.serial_port = None
        self.running = False
        self.buffer = ""
        self.current_image = None  # Store current PIL image for saving
        self.auto_save = False
        self.save_directory = os.path.join(os.getcwd(), "captured_images")
        self.image_counter = 0
        
        # Variables to store recognition info
        self.probability = None
        self.threshold = None
        self.match_status = None
        self.preprocessing_time = None
        self.inference_time = None
        self.tensor_info = {}
        
        # Create save directory if it doesn't exist
        if not os.path.exists(self.save_directory):
            os.makedirs(self.save_directory)
        
        self.setup_ui()
        
    def setup_ui(self):
        """Create the user interface."""
        # Top frame for controls
        control_frame = ttk.Frame(self.root, padding="10")
        control_frame.pack(side=tk.TOP, fill=tk.X)
        
        # Serial port controls
        ttk.Label(control_frame, text="Port:").pack(side=tk.LEFT, padx=5)
        self.port_var = tk.StringVar(value=self.SERIAL_PORT)
        self.port_entry = ttk.Entry(control_frame, textvariable=self.port_var, width=20)
        self.port_entry.pack(side=tk.LEFT, padx=5)
        
        ttk.Label(control_frame, text="Baud:").pack(side=tk.LEFT, padx=5)
        self.baud_var = tk.StringVar(value=str(self.BAUD_RATE))
        self.baud_entry = ttk.Entry(control_frame, textvariable=self.baud_var, width=10)
        self.baud_entry.pack(side=tk.LEFT, padx=5)
        
        # Connect/Disconnect button
        self.connect_btn = ttk.Button(control_frame, text="Connect", command=self.toggle_connection)
        self.connect_btn.pack(side=tk.LEFT, padx=5)
        
        # Status label
        self.status_var = tk.StringVar(value="Disconnected")
        self.status_label = ttk.Label(control_frame, textvariable=self.status_var, foreground="red")
        self.status_label.pack(side=tk.LEFT, padx=10)
        
        # Save controls
        ttk.Separator(control_frame, orient=tk.VERTICAL).pack(side=tk.LEFT, fill=tk.Y, padx=10)
        
        self.save_btn = ttk.Button(control_frame, text="Save Image", command=self.save_current_image)
        self.save_btn.pack(side=tk.LEFT, padx=5)
        
        self.auto_save_var = tk.BooleanVar(value=False)
        self.auto_save_check = ttk.Checkbutton(
            control_frame, 
            text="Auto-save", 
            variable=self.auto_save_var,
            command=self.toggle_auto_save
        )
        self.auto_save_check.pack(side=tk.LEFT, padx=5)
        
        self.choose_dir_btn = ttk.Button(control_frame, text="Choose Directory", command=self.choose_save_directory)
        self.choose_dir_btn.pack(side=tk.LEFT, padx=5)
        
        # Main content area with paned window
        paned = ttk.PanedWindow(self.root, orient=tk.HORIZONTAL)
        paned.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)
        
        # Left side - Image display and recognition info
        left_frame = ttk.Frame(paned)
        paned.add(left_frame, weight=3)
        
        image_frame = ttk.LabelFrame(left_frame, text="Image Display", padding="10")
        image_frame.pack(fill=tk.BOTH, expand=True)
        
        self.image_label = ttk.Label(image_frame, text="No image received yet", anchor=tk.CENTER)
        self.image_label.pack(fill=tk.BOTH, expand=True)
        
        # Recognition info frame below image
        recog_frame = ttk.LabelFrame(left_frame, text="Recognition Info", padding="10")
        recog_frame.pack(fill=tk.X, pady=(10, 0))
        
        # Match status (large, prominent)
        self.match_status_var = tk.StringVar(value="Waiting...")
        self.match_status_label = ttk.Label(recog_frame, textvariable=self.match_status_var, 
                                           font=('Arial', 16, 'bold'), anchor=tk.CENTER)
        self.match_status_label.pack(pady=5)
        
        # Probability info
        prob_frame = ttk.Frame(recog_frame)
        prob_frame.pack(fill=tk.X, pady=2)
        ttk.Label(prob_frame, text="Probability:", font=('Arial', 10, 'bold')).pack(side=tk.LEFT)
        self.probability_var = tk.StringVar(value="--")
        ttk.Label(prob_frame, textvariable=self.probability_var, font=('Arial', 10)).pack(side=tk.LEFT, padx=5)
        
        ttk.Label(prob_frame, text="Threshold:", font=('Arial', 10, 'bold')).pack(side=tk.LEFT, padx=(20, 0))
        self.threshold_var = tk.StringVar(value="--")
        ttk.Label(prob_frame, textvariable=self.threshold_var, font=('Arial', 10)).pack(side=tk.LEFT, padx=5)
        
        # Timing info
        timing_frame = ttk.Frame(recog_frame)
        timing_frame.pack(fill=tk.X, pady=2)
        ttk.Label(timing_frame, text="Preprocessing:", font=('Arial', 9)).pack(side=tk.LEFT)
        self.preprocess_time_var = tk.StringVar(value="-- ms")
        ttk.Label(timing_frame, textvariable=self.preprocess_time_var, font=('Arial', 9)).pack(side=tk.LEFT, padx=5)
        
        ttk.Label(timing_frame, text="Inference:", font=('Arial', 9)).pack(side=tk.LEFT, padx=(20, 0))
        self.inference_time_var = tk.StringVar(value="-- ms")
        ttk.Label(timing_frame, textvariable=self.inference_time_var, font=('Arial', 9)).pack(side=tk.LEFT, padx=5)
        
        # Tensor info
        tensor_frame = ttk.Frame(recog_frame)
        tensor_frame.pack(fill=tk.X, pady=2)
        self.tensor_info_var = tk.StringVar(value="")
        ttk.Label(tensor_frame, textvariable=self.tensor_info_var, font=('Arial', 8), 
                 foreground="gray").pack(side=tk.LEFT)
        
        # Right side - Log/Console
        log_frame = ttk.LabelFrame(paned, text="Console Log", padding="10")
        paned.add(log_frame, weight=1)
        
        self.log_text = scrolledtext.ScrolledText(log_frame, wrap=tk.WORD, height=20, width=30)
        self.log_text.pack(fill=tk.BOTH, expand=True)
        
        # Bottom frame for image info
        info_frame = ttk.Frame(self.root, padding="5")
        info_frame.pack(side=tk.BOTTOM, fill=tk.X)
        
        self.info_var = tk.StringVar(value="")
        ttk.Label(info_frame, textvariable=self.info_var).pack(side=tk.LEFT)
        
        self.save_info_var = tk.StringVar(value=f"Save directory: {self.save_directory}")
        ttk.Label(info_frame, textvariable=self.save_info_var, foreground="blue").pack(side=tk.RIGHT, padx=10)
        
    def log(self, message):
        """Add message to the log console."""
        self.log_text.insert(tk.END, message + "\n")
        self.log_text.see(tk.END)
    
    def toggle_auto_save(self):
        """Toggle auto-save mode."""
        self.auto_save = self.auto_save_var.get()
        if self.auto_save:
            self.log("Auto-save enabled")
        else:
            self.log("Auto-save disabled")
    
    def choose_save_directory(self):
        """Open dialog to choose save directory."""
        directory = filedialog.askdirectory(
            title="Choose Save Directory",
            initialdir=self.save_directory
        )
        if directory:
            self.save_directory = directory
            self.save_info_var.set(f"Save directory: {self.save_directory}")
            self.log(f"Save directory changed to: {self.save_directory}")
    
    def save_current_image(self):
        """Save the currently displayed image."""
        if self.current_image is None:
            self.log("No image to save")
            return
        
        try:
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            self.image_counter += 1
            filename = f"esp32_capture_{timestamp}_{self.image_counter:04d}.jpg"
            filepath = os.path.join(self.save_directory, filename)
            
            self.current_image.save(filepath, "JPEG")
            self.log(f"Image saved: {filename}")
            self.save_info_var.set(f"Last saved: {filename}")
            
        except Exception as e:
            self.log(f"Error saving image: {e}")
        
    def toggle_connection(self):
        """Connect or disconnect from serial port."""
        if self.running:
            self.disconnect()
        else:
            self.connect()
            
    def connect(self):
        """Connect to the serial port and start reading."""
        try:
            port = self.port_var.get()
            baud = int(self.baud_var.get())
            
            self.serial_port = serial.Serial(port, baud, timeout=self.TIMEOUT)
            self.running = True
            
            self.status_var.set("Connected")
            self.status_label.config(foreground="green")
            self.connect_btn.config(text="Disconnect")
            
            self.log(f"Connected to {port} at {baud} baud")
            
            # Start reading thread
            self.read_thread = threading.Thread(target=self.read_serial, daemon=True)
            self.read_thread.start()
            
        except Exception as e:
            self.log(f"Connection error: {e}")
            self.list_available_ports()
            
    def disconnect(self):
        """Disconnect from serial port."""
        self.running = False
        
        if self.serial_port and self.serial_port.is_open:
            self.serial_port.close()
            
        self.status_var.set("Disconnected")
        self.status_label.config(foreground="red")
        self.connect_btn.config(text="Connect")
        
        self.log("Disconnected")
        
    def list_available_ports(self):
        """List available serial ports."""
        import serial.tools.list_ports
        ports = serial.tools.list_ports.comports()
        
        self.log("\nAvailable ports:")
        for port in ports:
            self.log(f"  - {port.device}: {port.description}")
            
    def find_base64_image(self, data):
        """Extract base64 encoded image from serial data."""
        # Look for base64 data between IMAGE START and IMAGE END markers
        # The pattern captures everything between the markers, then we extract just the base64 part
        pattern = r'=== IMAGE START ===(.*?)=== IMAGE END ==='
        matches = re.findall(pattern, data, re.DOTALL)
        
        if matches:
            result = []
            for match in matches:
                # Extract lines that look like base64 (starts with /9j/ for JPEG)
                lines = match.strip().split('\n')
                base64_lines = [line.strip() for line in lines if line.strip() and not line.startswith('Filename:') and not line.startswith('Size:')]
                if base64_lines:
                    # Join all base64 lines together
                    base64_str = ''.join(base64_lines)
                    result.append(base64_str)
            return result
        
        return []
        
    def decode_and_display_image(self, base64_string):
        """Decode base64 string and display the image."""
        try:
            # Clean the base64 string - remove any whitespace or newlines
            clean_base64 = base64_string.strip().replace('\n', '').replace('\r', '').replace(' ', '')
            
            self.log(f"Attempting to decode {len(clean_base64)} chars of base64 data")
            
            # Decode base64 string
            image_data = base64.b64decode(clean_base64)
            
            self.log(f"Decoded {len(image_data)} bytes of image data")
            
            # Convert to PIL Image
            image = Image.open(io.BytesIO(image_data))
            
            # Store the original image for saving
            self.current_image = image.copy()
            
            # Auto-save if enabled
            if self.auto_save:
                self.save_current_image()
            
            # Resize image to fit the display area while maintaining aspect ratio
            display_width = 600
            display_height = 500
            image.thumbnail((display_width, display_height), Image.Resampling.LANCZOS)
            
            # Convert to PhotoImage
            photo = ImageTk.PhotoImage(image)
            
            # Update display on main thread
            self.root.after(0, self.update_image_display, photo, self.current_image.size)
            
            self.log(f"Image displayed! Size: {self.current_image.size}")
            return True
            
        except Exception as e:
            self.log(f"Error decoding/displaying image: {e}")
            return False
            
    def update_image_display(self, photo, original_size):
        """Update the image display (must be called from main thread)."""
        self.image_label.config(image=photo, text="")
        self.image_label.image = photo  # Keep a reference
        self.info_var.set(f"Image size: {original_size[0]}x{original_size[1]} pixels")
    
    def update_recognition_info(self):
        """Update the recognition info display (must be called from main thread)."""
        # Update match status
        if self.match_status:
            self.match_status_var.set(self.match_status)
            if "MATCH" in self.match_status.upper() and "NOT" not in self.match_status.upper():
                self.match_status_label.config(foreground="green")
            elif "NOT MATCH" in self.match_status.upper() or "UNAUTHORIZED" in self.match_status.upper():
                self.match_status_label.config(foreground="red")
            else:
                self.match_status_label.config(foreground="orange")
        
        # Update probability
        if self.probability is not None:
            self.probability_var.set(f"{self.probability:.4f}")
        
        # Update threshold
        if self.threshold is not None:
            self.threshold_var.set(f"{self.threshold:.4f}")
        
        # Update timing
        if self.preprocessing_time is not None:
            self.preprocess_time_var.set(f"{self.preprocessing_time} ms")
        
        if self.inference_time is not None:
            self.inference_time_var.set(f"{self.inference_time} ms")
        
        # Update tensor info
        if self.tensor_info:
            info_parts = []
            if 'type' in self.tensor_info:
                type_map = {9: 'int8', 0: 'float32'}
                type_str = type_map.get(self.tensor_info['type'], str(self.tensor_info['type']))
                info_parts.append(f"Type: {type_str}")
            if 'scale' in self.tensor_info:
                info_parts.append(f"Scale: {self.tensor_info['scale']}")
            if 'zero_point' in self.tensor_info:
                info_parts.append(f"Zero point: {self.tensor_info['zero_point']}")
            self.tensor_info_var.set(" | ".join(info_parts))
    
    def parse_recognition_info(self, text):
        """Parse recognition information from serial output."""
        # Reset values
        self.probability = None
        self.threshold = None
        self.match_status = None
        self.preprocessing_time = None
        self.inference_time = None
        self.tensor_info = {}
        
        # Parse timing: "Preprocessing: 0 ms, Inference: 218 ms"
        timing_match = re.search(r'Preprocessing:\s*(\d+)\s*ms,\s*Inference:\s*(\d+)\s*ms', text, re.IGNORECASE)
        if timing_match:
            self.preprocessing_time = int(timing_match.group(1))
            self.inference_time = int(timing_match.group(2))
        
        # Parse probability: "Probability: 0.0039 (threshold: 0.9394)"
        prob_match = re.search(r'Probability:\s*([0-9.]+)\s*\(threshold:\s*([0-9.]+)\)', text, re.IGNORECASE)
        if prob_match:
            self.probability = float(prob_match.group(1))
            self.threshold = float(prob_match.group(2))
        
        # Parse match status: "Face MATCH" or "Face NOT MATCH - Unauthorized"
        if re.search(r'Face\s+NOT\s+MATCH', text, re.IGNORECASE):
            self.match_status = "Face NOT MATCH - Unauthorized"
        elif re.search(r'Face\s+MATCH', text, re.IGNORECASE):
            self.match_status = "Face MATCH - Authorized"
        
        # Parse tensor info: "Input tensor type: 9 (0=float32, 9=int8)"
        tensor_type_match = re.search(r'Input tensor type:\s*(\d+)', text, re.IGNORECASE)
        if tensor_type_match:
            self.tensor_info['type'] = int(tensor_type_match.group(1))
        
        # Parse scale and zero_point: "Input scale: 0.003922, zero_point: -128"
        scale_match = re.search(r'Input scale:\s*([0-9.]+),\s*zero_point:\s*(-?\d+)', text, re.IGNORECASE)
        if scale_match:
            self.tensor_info['scale'] = float(scale_match.group(1))
            self.tensor_info['zero_point'] = int(scale_match.group(2))
        
        # Update display on main thread
        self.root.after(0, self.update_recognition_info)
        
    def read_serial(self):
        """Read data from serial port in a separate thread."""
        import time
        while self.running:
            try:
                if self.serial_port and self.serial_port.in_waiting > 0:
                    # Read data from serial port
                    data = self.serial_port.readline().decode('utf-8', errors='ignore').strip()
                    
                    if data:
                        self.log(f"RX: {data[:50]}...")
                        self.buffer += data + "\n"
                        
                        # Try to find base64 encoded images
                        matches = self.find_base64_image(self.buffer)
                        
                        for match in matches:
                            self.log(f"Found base64 image ({len(match)} chars)")
                            if self.decode_and_display_image(match):
                                # Wait a bit to accumulate the recognition info lines
                                time.sleep(0.2)
                                
                                # Read any remaining data
                                while self.serial_port.in_waiting > 0:
                                    extra_data = self.serial_port.readline().decode('utf-8', errors='ignore').strip()
                                    if extra_data:
                                        self.log(f"RX: {extra_data[:50]}...")
                                        self.buffer += extra_data + "\n"
                                
                                # Parse recognition info from the buffer (after IMAGE END)
                                end_marker = "=== IMAGE END ==="
                                if end_marker in self.buffer:
                                    # Get text after the image end marker
                                    end_index = self.buffer.find(end_marker) + len(end_marker)
                                    info_text = self.buffer[end_index:]
                                    self.log(f"Parsing recognition info from: {info_text[:200]}")
                                    self.parse_recognition_info(info_text)
                                
                                # Clear buffer after successful decode
                                self.buffer = ""
                                break
                        
                        # Prevent buffer from growing too large
                        if len(self.buffer) > 1000000:  # 1MB limit
                            self.buffer = self.buffer[-500000:]  # Keep last 500KB
                            
            except Exception as e:
                if self.running:  # Only log if we're still supposed to be running
                    self.log(f"Read error: {e}")
                    self.disconnect()
                break
                
    def on_closing(self):
        """Handle window closing."""
        self.disconnect()
        self.root.destroy()


def main():
    root = tk.Tk()
    app = SerialImageViewer(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    root.mainloop()


if __name__ == "__main__":
    main()
