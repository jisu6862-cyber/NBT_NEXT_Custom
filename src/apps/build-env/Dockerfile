FROM qnx65-x86
RUN (python3 -m pip install --break-system-packages pillow || (apt-get update && apt-get install -y python3-pil)) && python3 -c 'import PIL; print(PIL.__version__)'

