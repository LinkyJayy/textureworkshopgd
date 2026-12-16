# Used when Railway deploys from the repository root
FROM node:24-slim
WORKDIR /app
ENV NODE_ENV=production
COPY server/package.json server/package-lock.json ./
RUN npm ci --omit=dev
COPY server/src ./src
CMD ["node", "src/index.js"]
