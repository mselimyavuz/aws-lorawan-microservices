# AWS LoRaWAN Microservices Platform

A scalable, asynchronous backend system designed to ingest, process, and serve telemetry data from LoRaWAN IoT devices. Deployed on AWS EC2 using Python (Flask/Gunicorn), Nginx, and PostgreSQL.

## Architecture
The system is composed of three decoupled microservices:

1.  **Webhook Listener:** High-throughput endpoint that receives encoded payloads from LoRaWAN network servers (LNS).
2.  **Queue Manager:** Asynchronous worker that processes data streams and handles database writes to prevent locking during traffic spikes.
3.  **Batch API:** RESTful interface for serving aggregated time-series data to the frontend dashboard.

## Infrastructure Stack
* **Compute:** AWS EC2 (managed via Systemd units)
* **Reverse Proxy:** Nginx (handling SSL termination and load balancing)
* **Database:** PostgreSQL (Time-series optimization)
* **Language:** Python 3.10+

## Key Engineering Decisions
* **Custom Binary Encoding:** Implemented a C-based encoding scheme to reduce LoRaWAN payload size by 40%, minimizing bandwidth costs.
* **Systemd Management:** All services are demonized using custom systemd unit files for auto-recovery and logging.
* **Security:** Services run as non-root users behind a reverse proxy; strict firewall rules applied via AWS Security Groups.
