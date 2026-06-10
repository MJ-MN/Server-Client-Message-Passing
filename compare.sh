LOGS_DIR="./logs"

for log in "${LOGS_DIR}"/*; do
    diff "$log" "$LOGS_DIR"/client_0.log
done
