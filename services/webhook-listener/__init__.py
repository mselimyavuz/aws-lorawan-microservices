# /var/www/html/hook/__init__.py

from datetime import datetime
from dotenv import load_dotenv
from flask import Flask, request, jsonify

import dotenv
import json
import os
import subprocess
import sys

import ingest
import touch_files


app = Flask(__name__)

touch_files.ensure_paths_exist()
load_dotenv()

LOG_FILE=os.getenv("LOG_FILE")
STATUS_FILE=os.getenv("STATUS_FILE")
ERROR_FILE=os.getenv("ERROR_FILE")
API_KEY=os.getenv("API_KEY")

def log_to_file(message, filename):
    with open(filename, 'a') as f:
        print(message, file=f)

def validate_api_key(api_key):
    return api_key == API_KEY

@app.route('/', methods=['POST'])
def webhook():
    data = request.json
    api_key = request.headers.get('X-Downlink-Apikey')
    formatted_datetime = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

    #log_to_file(f'DATA RECEIVED AT {formatted_datetime}'.center(45, '#'), LOG_FILE)

    # 1. Validation (API Key)
    if not api_key or not validate_api_key(api_key):
        error_msg = 'API KEY IS MISSING' if not api_key else 'INVALID API KEY'
        log_to_file(error_msg, LOG_FILE)
        return jsonify({'error': error_msg}), 401 if not api_key else 403

    #log_to_file(str(data), LOG_FILE)

    # Call the ingestion function directly with the Python dict
    success, message = ingest.process_data_entry(data)
    #log_to_file(success, STATUS_FILE)
    #log_to_file(message, STATUS_FILE)

    if success:
        #log_to_file(f'SUCCESS: {message}', LOG_FILE)
        status_code = 200
        response_status = 'success' # Ensure the response JSON is consistent
    else:
        # LOGGING CRITICAL FAILURE DETAILS
        # The 'message' variable now contains the precise error from psycopg2 or parsing.
        log_to_file(f'FAILURE: {message}', LOG_FILE)
        log_to_file(f'[{formatted_datetime}] Ingestion Failed: {message}\nPayload: {str(data)}', ERROR_FILE)
        status_code = 500
        response_status = 'failed'

    #log_to_file('END OF DATA'.center(45, '#'), LOG_FILE)

    # Return the failure message to the hook sender (and your logs)
    return jsonify({'status': response_status, 'message': message}), status_code

