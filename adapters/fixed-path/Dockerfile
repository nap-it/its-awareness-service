FROM debian:bullseye-slim AS base

ENV TZ=Europe/Lisbon
RUN ln -snf /usr/share/zoneinfo/$TZ /etc/localtime && echo $TZ > /etc/timezone

RUN printf "deb http://archive.debian.org/debian-archive/debian bullseye-backports main non-free\ndeb-src http://archive.debian.org/debian-archive/debian bullseye-backports main non-free\n" > /etc/apt/sources.list.d/backports.list


# Set working directory
WORKDIR /

RUN apt-get update && \ 
    apt-get install -y --no-install-recommends \
    build-essential \
    gcc \
    make \
    cmake/bullseye-backports \
    cmake-data/bullseye-backports \
    git \
    libssl-dev \
    libboost-all-dev \
    curl \
    libcurl4-openssl-dev \
    wget \
    python3-pip \
    ca-certificates \
    gpsd\
    libgps-dev

# ------------------------- MQTT Libraries -------------------------
WORKDIR /tmp
RUN git clone https://github.com/eclipse/paho.mqtt.c.git
WORKDIR /tmp/paho.mqtt.c
RUN git checkout v1.3.13
RUN cmake -Bbuild -H. -DPAHO_ENABLE_TESTING=OFF -DPAHO_BUILD_STATIC=ON -DPAHO_WITH_SSL=ON -DPAHO_HIGH_PERFORMANCE=ON
RUN cmake --build build/ --target install
RUN ldconfig

WORKDIR /tmp
RUN git clone https://github.com/eclipse/paho.mqtt.cpp
WORKDIR /tmp/paho.mqtt.cpp
RUN git checkout v1.3.2
RUN cmake -Bbuild -H. -DPAHO_BUILD_STATIC=ON -DPAHO_BUILD_DOCUMENTATION=OFF -DPAHO_BUILD_SAMPLES=ON
RUN cmake --build build/ --target install
RUN ldconfig

WORKDIR /
COPY *.h .
COPY *.hpp .
COPY *.cpp .
COPY CMakeLists.txt .

WORKDIR /
RUN git -c http.sslVerify=false clone https://github.com/gabime/spdlog.git
WORKDIR /spdlog
RUN git checkout v1.11.0
WORKDIR /
RUN git -c http.sslVerify=false clone https://github.com/nap-it/paho.mqtt.cpp.wrapper.git paho-mqtt-cpp-wrapper
RUN git -c http.sslVerify=false clone https://github.com/Tencent/rapidjson.git
WORKDIR /rapidjson
RUN git checkout 012be8528783cdbf4b7a9e64f78bd8f056b97e24 \
    && mv include/rapidjson/* . && rmdir include/rapidjson include


RUN cd / && \
mkdir build && \
cd build && \
cmake .. && \
make 
    
FROM debian:bullseye-slim AS runner

RUN apt-get update && \ 
    apt-get install -y --no-install-recommends \
    libssl-dev \
    libboost-date-time1.74.0 \
    libboost-program-options1.74.0 \
    libboost-system1.74.0 \
    libcurl4-openssl-dev \
    gpsd\
    libgps-dev


COPY --from=base /usr/local/lib/libpaho-mqtt3*.so* /usr/local/lib/
COPY --from=base /usr/local/lib/libpaho-mqttpp3.so* /usr/local/lib/

RUN ldconfig

# Copy the built application from the build stage
COPY --from=base /build/FixedPathAdapter /FixedPathAdapter

# Set the entrypoint to the application
ENTRYPOINT ["/FixedPathAdapter"]




 
