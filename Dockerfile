# KarachiChal for a Hugging Face Docker Space (works on any Docker host)
# build stage: Linux g++ through the Makefile; the tests must pass or the image is not built
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN make clean && make server && make test

# run stage: only the server, the frontend and the map
FROM debian:bookworm-slim
# Hugging Face runs the container as user id 1000
RUN useradd --create-home --uid 1000 user \
    && mkdir -p /home/user/app && chown user:user /home/user/app
WORKDIR /home/user/app
COPY --from=build --chown=user /src/build/karachichal build/karachichal
COPY --chown=user frontend frontend
COPY --chown=user data/karachi_map.json data/karachi_map.json
COPY --chown=user data/demo data/demo
ENV PORT=7860
# no default admin password here: set ADMIN_PASSWORD as a secret in the Space settings
ENV ADMIN_PASSWORD=""
USER user
EXPOSE 7860
CMD ["./build/karachichal"]
