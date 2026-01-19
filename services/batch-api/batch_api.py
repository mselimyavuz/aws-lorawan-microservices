# /var/www/get/batch_api.py

from flask import Flask, request, jsonify
import json
import os
import datetime

app = Flask(__name__)

# --- Configuration: Use the correct, secure path ---
BATCH_FILE = '/var/www/get/accumulated_data.json'

# --- Utility Functions for File Management ---

def load_data():
    """Loads all accumulated data from the JSON Lines file."""
    if not os.path.exists(BATCH_FILE) or os.stat(BATCH_FILE).st_size == 0:
        return []
    try:
        with open(BATCH_FILE, 'r') as f:
            # Read each line as a separate JSON object
            data = [json.loads(line) for line in f if line.strip()]
        return data
    except Exception as e:
        # Log this error in a real system
        print(f"Error reading batch file: {e}") 
        return []

def save_data(payload):
    """Appends a new JSON object (the sensor data) to the file."""
    try:
        # Open in append mode ('a') to write JSON Lines
        with open(BATCH_FILE, 'a') as f:
            f.write(json.dumps(payload) + '\n')
        return True
    except Exception as e:
        print(f"Error writing to batch file: {e}")
        return False

def reset_data():
    """Clears the batch file by truncating it."""
    try:
        # Open in write mode ('w') which clears the file
        with open(BATCH_FILE, 'w') as f:
            f.write("")
        return True
    except Exception as e:
        print(f"Error resetting batch file: {e}")
        return False

# --- Flask Endpoints ---

@app.route('/accumulate', methods=['POST'])
def accumulate():
    """Receives sensor JSON and appends it to the file."""
    if not request.is_json:
        return jsonify({'error': 'Payload must be JSON'}), 400
    
    data = request.json
    
    # Extract only necessary data from the rich notification payload
    payload = {
        'dev_eui': data.get('dev_eui'),
        'dev_id': data.get('dev_id'),
        'f_cnt': data.get('f_cnt'),
        'received_at': data.get('received_at'),
        'sensors': data.get('sensors', {})
    }
    
    if save_data(payload):
        return jsonify({'status': 'accumulated', 'f_cnt': payload['f_cnt']}), 200
    else:
        return jsonify({'error': 'File write failed'}), 500

@app.route('/export', methods=['GET'])
def export():
    """Exports all accumulated data, resets the file, and returns the batch."""
    
    # 1. Load all data from the file
    accumulated_data = load_data()
    count = len(accumulated_data)
    
    # 2. Reset the file immediately
    reset_successful = reset_data()
    
    if not reset_successful:
        header_message = f"WARNING: Exported {count} records, but file reset failed."
    else:
        header_message = f"Exported {count} records successfully."
    
    # 3. Construct the final JSON response
    response_data = {
        'timestamp_exported': datetime.datetime.now().isoformat(),
        'header': header_message,
        'count': count,
        'data': accumulated_data
    }
    
    # 4. Return the data
    return jsonify(response_data), 200

if __name__ == '__main__':
    app.run(host='0.0.0.0', port=5002)
