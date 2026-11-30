FROM gcc:13 AS builder
WORKDIR /app
COPY src/ ./src/
RUN g++ -std=c++17 -O2 -Wall -Wextra src/main.cpp -o bmi_server -pthread

FROM debian:bookworm-slim
WORKDIR /app
COPY --from=builder /app/bmi_server ./bmi_server
COPY public/ ./public/
ENV PORT=8080
EXPOSE 8080
CMD ["./bmi_server"]
