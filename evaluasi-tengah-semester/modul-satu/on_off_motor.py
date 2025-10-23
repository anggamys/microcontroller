import tkinter as tk
import serial
import time
import threading

class SerialApp:
    def __init__(self, master):
        self.master = master
        self.master.title("Kontrol ESP32")
        self.master.geometry("260x220")
        self.master.resizable(False, False)

        try:
            self.arduino = serial.Serial("/dev/ttyUSB0", 115200, timeout=1)
            time.sleep(2)
        except serial.SerialException:
            tk.messagebox.showerror("Error", "Gagal terhubung ke /dev/ttyUSB0")
            self.master.destroy()
            return

        tk.Label(master, text="Kontrol ESP32", font=("Arial", 12, "bold")).pack(pady=8)

        tk.Button(master, text="NYALAKAN", width=20,
                  command=lambda: self.send_command("1")).pack(pady=5)
        tk.Button(master, text="MATIKAN", width=20,
                  command=lambda: self.send_command("0")).pack(pady=5)

        tk.Label(master, text="Kecepatan Motor (0–255)").pack(pady=5)
        self.speed_var = tk.IntVar(value=200)
        tk.Scale(master, from_=0, to=255, orient="horizontal",
                 variable=self.speed_var, length=200,
                 command=self.update_speed).pack()

        self.status = tk.Label(master, text="Status: Siap")
        self.status.pack(pady=5)

        tk.Button(master, text="Keluar", width=15,
                  command=self.exit_app).pack(pady=5)

    def send_command(self, cmd):
        def worker():
            try:
                self.arduino.write((cmd + "\n").encode())
                self.arduino.flush()
                self.status.config(text=f"Perintah '{cmd}' dikirim")
            except serial.SerialException:
                self.status.config(text="Gagal mengirim perintah")
        threading.Thread(target=worker, daemon=True).start()

    def update_speed(self, val):
        def worker():
            try:
                cmd = f"S{int(val)}\n"
                self.arduino.write(cmd.encode())
                self.arduino.flush()
                self.status.config(text=f"Kecepatan: {val}")
            except serial.SerialException:
                self.status.config(text="Gagal ubah kecepatan")
        threading.Thread(target=worker, daemon=True).start()

    def exit_app(self):
        if self.arduino and self.arduino.is_open:
            self.arduino.close()
        self.master.destroy()

if __name__ == "__main__":
    root = tk.Tk()
    app = SerialApp(root)
    root.mainloop()
