#pragma once
#include <fstream>
#include <cstdint>

class binary_writer
{
	std::ofstream file_;

public:
	explicit binary_writer(const char* file, bool append = false);
	~binary_writer();

	binary_writer(const binary_writer& other) = delete;
	binary_writer& operator=(const binary_writer& other) = delete;
	binary_writer(binary_writer&& other) noexcept;
	binary_writer& operator=(binary_writer&& other) noexcept;

	bool good() const;

	void write(const void* data, size_t size);
	void write(char byte, size_t amount);

	template <typename T>
	void write(const T& value);

	void seek(size_t position);
	size_t head_position();

	void close();
};

class binary_reader
{
	const char* path_;
	std::ifstream file_;

public:
	explicit binary_reader(const char* file);
	~binary_reader();

	binary_reader(const binary_reader& other) = delete;
	binary_reader& operator=(const binary_reader& other) = delete;
	binary_reader(binary_reader&& other) noexcept;
	binary_reader& operator=(binary_reader&& other) noexcept;

	bool open();
	bool good() const;
	
	void read(void* destination, size_t amount);

	std::string get_line(char delimiter = '\n');
	void get_line(std::string& destination, char delimiter = '\n');
	
	template <typename T>
	auto read() -> T;

	void seek(int64_t position);
	uint64_t file_size();
	uint64_t head_position();

	void close();
};

inline bool binary_reader::good() const
{
	return file_.good();
}


template <typename T>
void binary_writer::write(const T& value)
{
	file_.write((const char*)&value, sizeof(T));
}

template <typename T>
auto binary_reader::read() -> T
{
	T value;
	file_.read((char*)&value, sizeof(T));
	return value;
}


