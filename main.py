import tkinter as tk
from tkinter import messagebox
import paho.mqtt.client as mqtt
import json
import threading

# MQTT config (HiveMQ public)
BROKER = "broker.hivemq.com"
PORT = 1883
START_TOPIC = "esp/game/start"
ANSWER_TOPIC = "esp/game/answer"
STATUS_TOPIC = "esp/game/status"

# Global vars
client = None
root = None
question_label = None
answer_entry = None
status_label = None
led_green_labels = []
led_red_labels = []
timer_label = None
game_active = False

def on_connect(client, userdata, flags, rc):
    if rc == 0:
        print("Connected to HiveMQ")
        client.subscribe(STATUS_TOPIC)
    else:
        print(f"Connection failed, rc={rc}")
        messagebox.showerror("Error", "Gagal connect ke HiveMQ!")

def on_message(client, userdata, msg):
    if msg.topic == STATUS_TOPIC:
        try:
            data = json.loads(msg.payload.decode())
            update_gui(data)
        except json.JSONDecodeError:
            print("Invalid JSON received")

def update_gui(data):
    question = data.get("question", "Menunggu...")
    question_label.config(text=question if question else "Game selesai")
    
    correct = data.get("correct_count", 0)
    chance = data.get("chance_count", 0)
    status_label.config(text=f"Benar: {correct}/3 | Kesempatan: {2 - chance}")
    
    green_states = data.get("led_green", [0,0,0])
    for i, state in enumerate(green_states):
        led_green_labels[i].config(bg="green" if state else "gray")
    
    red_states = data.get("led_red", [0,0])
    for i, state in enumerate(red_states):
        led_red_labels[i].config(bg="red" if state else "gray")
    
    remaining = data.get("remaining_time", 0) // 1000
    timer_label.config(text=f"Waktu: {remaining}s")
    
    if data.get("game_over", False):
        messagebox.showinfo("Game Over", f"Game selesai! Skor: {correct}/3")
        submit_button.config(state="disabled")
        answer_entry.config(state="disabled")
        global game_active
        game_active = False
        start_button.config(state="normal")

def start_game():
    global game_active
    if client.is_connected():
        client.publish(START_TOPIC, "start")
        game_active = True
        start_button.config(state="disabled")
        submit_button.config(state="normal")
        answer_entry.config(state="normal")
        update_gui({"question": "Menunggu pertanyaan...", "remaining_time": 10000})
    else:
        messagebox.showerror("Error", "MQTT not connected!")

def submit_answer():
    if not game_active:
        messagebox.showwarning("Warning", "Game belum dimulai!")
        return
    answer = answer_entry.get().strip()
    if answer:
        client.publish(ANSWER_TOPIC, answer)
        answer_entry.delete(0, tk.END)
    else:
        messagebox.showwarning("Warning", "Masukkan jawaban!")

def exit_game():
    client.loop_stop()
    client.disconnect()
    root.quit()

def setup_mqtt():
    global client
    client = mqtt.Client(client_id="PythonGUI-" + str(random.randint(0, 10000)))
    client.on_connect = on_connect
    client.on_message = on_message
    try:
        client.connect(BROKER, PORT, 60)
        client.loop_start()
    except Exception as e:
        print(f"MQTT connection failed: {e}")
        messagebox.showerror("Error", "Gagal connect ke HiveMQ!")

def create_gui():
    global root, question_label, answer_entry, status_label, led_green_labels, led_red_labels, timer_label, submit_button, start_button
    
    root = tk.Tk()
    root.title("Game Teka-Teki ESP32")
    root.geometry("400x500")
    
    start_button = tk.Button(root, text="Start Game", command=start_game, font=("Arial", 14))
    start_button.pack(pady=10)
    
    question_label = tk.Label(root, text="Klik Start untuk mulai", font=("Arial", 12), wraplength=350)
    question_label.pack(pady=10)
    
    answer_entry = tk.Entry(root, font=("Arial", 12), state="disabled", width=30)
    answer_entry.pack(pady=5)
    
    submit_button = tk.Button(root, text="Submit", command=submit_answer, state="disabled", font=("Arial", 12))
    submit_button.pack(pady=5)
    
    timer_label = tk.Label(root, text="Waktu: 10s", font=("Arial", 10))
    timer_label.pack(pady=5)
    
    status_label = tk.Label(root, text="Benar: 0/3 | Kesempatan: 2", font=("Arial", 10))
    status_label.pack(pady=5)
    
    tk.Label(root, text="LED Hijau:", font=("Arial", 10)).pack()
    green_frame = tk.Frame(root)
    green_frame.pack(pady=5)
    for i in range(3):
        label = tk.Label(green_frame, text=f"Q{i+1}", bg="gray", width=5, height=1)
        label.pack(side=tk.LEFT, padx=5)
        led_green_labels.append(label)
    
    tk.Label(root, text="LED Merah:", font=("Arial", 10)).pack()
    red_frame = tk.Frame(root)
    red_frame.pack(pady=5)
    for i in range(2):
        label = tk.Label(red_frame, text=f"#{i+1}", bg="gray", width=5, height=1)
        label.pack(side=tk.LEFT, padx=5)
        led_red_labels.append(label)
    
    exit_button = tk.Button(root, text="Exit", command=exit_game, font=("Arial", 12))
    exit_button.pack(pady=20)
    
    root.mainloop()

if __name__ == "__main__":
    import random
    setup_mqtt()
    create_gui()