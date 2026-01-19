# queue_manager.py (Updated for Display)

from flask import Flask, request, jsonify, render_template
import os
import json

app = Flask(__name__)

# --- Simple, non-persistent storage for the last received payload ---
# NOTE: This variable will reset if the Flask application restarts.
LATEST_PAYLOAD = {
    "dev_eui": "N/A", 
    "received_at": "N/A",
    "sensors": {"status": "Waiting for first uplink..."}
}

BATCH_FILE = "/var/www/get/accumulated_data.json"
COUNT = 0

def log_to_file(message):
    with open('qm.log', 'a') as f:
        print(message,file=f)

def load_data_size():
    """Loads all accumulated data from the JSON Lines file."""
    if not os.path.exists(BATCH_FILE) or os.stat(BATCH_FILE).st_size == 0:
        return []
    try:
        with open(BATCH_FILE, 'r') as f:
            # Read each line as a separate JSON object
            data = [json.loads(line) for line in f if line.strip()]
        return len(data)
    except Exception as e:
        # Log this error in a real system
        print(f"Error reading batch file: {e}")
        return 0


@app.route('/enqueue', methods=['POST'])
def enqueue_data():
    """Receives data from the local db_listener (Producer)."""
    global LATEST_PAYLOAD
    global COUNT
    count = {"count": load_data_size()}
    COUNT = count
    if not request.is_json:
        return jsonify({"error": "Missing JSON"}), 400
        
    data = request.json
    
    # 1. Update the local variable with the new data
    # We only store the relevant parts of the rich notification payload
    LATEST_PAYLOAD = {
        "dev_eui": data.get("dev_eui", "UNKNOWN"),
        "dev_id": data.get("dev_id", "UNKNOWN"),
        "received_at": data.get("received_at", "N/A"),
        "f_cnt": data.get("f_cnt", "N/A"),
        "sensors": data.get("sensors", {})
    }
    print(f"COUNT: {count}")
    # log_to_file(f"Queue Manager received data for EUI: {data['dev_eui']}. Display data updated. {count.get('count')} sensor data count.")

    return jsonify({"status": "received", "display_updated": True}), 200

@app.route('/')
def index():
    """Serves the index.html template with the latest payload data."""
    global COUNT
    # Render the template, passing the global variable
    return render_template('index.html', payload=LATEST_PAYLOAD, count=COUNT)

if __name__ == '__main__':
    app.run(host='0.0.0.0', port=5001) 
